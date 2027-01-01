// The plugin "session-start": how the desktop first appears. Until the
// wallpaper and the shell's first panel are there, every screen shows the
// login window's backdrop; then the desktop grows to its size on black while
// the backdrop over it fades, as OS X 10.9's loginwindow does it
// (docs/re/RE_SPEC_LoginWindow.md). The bars come last: the menu bar at once,
// the dock rising from the screen's edge.
//
// It happens once. Loaded into a running session, the plugin does nothing.

#include <algorithm>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <wayfire/core.hpp>
#include <wayfire/option-wrapper.hpp>
#include <wayfire/output-layout.hpp>
#include <wayfire/output.hpp>
#include <wayfire/plugin.hpp>
#include <wayfire/render-manager.hpp>
#include <wayfire/render.hpp>
#include <wayfire/scene.hpp>
#include <wayfire/signal-definitions.hpp>
#include <wayfire/util.hpp>
#include <wayfire/util/duration.hpp>
#include <wayfire/view-helpers.hpp>
#include <wayfire/view-transform.hpp>
#include <wayfire/view.hpp>
#include <wayfire/workarea.hpp>
#include <wayfire/workspace-set.hpp>

#include "../glow/glow.hpp"

namespace session_start
{
// After wallpaper and panel have come: the rest of the shell follows them.
constexpr int SETTLE_MS = 400;
// A session without them must not stay behind the backdrop.
constexpr int LONGEST_WAIT_MS = 6000;
const std::string TRANSFORMER_NAME = "session-start";

/** One screen's cover, from its making to its end. */
class cover_t
{
    wf::output_t *output;
    wf::animation::simple_animation_t& progress;
    double scale;
    std::unique_ptr<wf::owned_texture_t> backdrop;

    wf::effect_hook_t next_frame = [=] ()
    {
        output->render->damage_whole();
        output->render->schedule_redraw();
    };

    wf::post_hook_t draw = [=] (wf::auxilliary_buffer_t& source, const wf::render_buffer_t& destination)
    {
        const double shown = progress;
        const auto size = destination.get_size();
        // The desktop's picture is turned like the screen already.
        wf::render_target_t pixels{destination};
        pixels.geometry = {0, 0, double(size.width), double(size.height)};
        // The backdrop is not.
        wf::render_target_t screen = pixels;
        screen.geometry = output->get_relative_geometry();
        screen.wl_transform = output->handle->transform;
        screen.scale = output->handle->scale;

        wf::render_pass_params_t params;
        params.target = pixels;
        wf::render_pass_t pass{params};
        pass.run_partial();

        const wf::regionf_t everywhere{pixels.geometry};
        pass.clear(everywhere, {0, 0, 0, 1});
        const double part = scale + (1 - scale) * shown;
        const double width = size.width * part;
        const double height = size.height * part;
        pass.add_texture(wf::texture_t::from_aux(source), pixels,
            {(size.width - width) / 2, (size.height - height) / 2, width, height}, everywhere);
        if (backdrop)
        {
            pass.add_texture(backdrop->get_texture(), screen, screen.geometry,
                wf::regionf_t{screen.geometry}, float(1 - shown));
        } else
        {
            pass.add_rect({0, 0, 0, 1 - shown}, pixels, pixels.geometry, everywhere);
        }
        pass.submit();
    };

  public:
    cover_t(wf::output_t *output, wf::animation::simple_animation_t& progress, double scale,
        const std::string& look_text) : output(output), progress(progress), scale(scale)
    {
        const auto area = output->get_relative_geometry();
        glow::look_t look;
        if (look.read(look_text))
        {
            backdrop = glow::draw(look, {int(area.width), int(area.height)});
        }
        output->render->add_effect(&next_frame, wf::OUTPUT_EFFECT_PRE);
        output->render->add_post(&draw);
        output->render->damage_whole();
        output->render->schedule_redraw();
    }

    cover_t(const cover_t&) = delete;
    cover_t& operator =(const cover_t&) = delete;

    ~cover_t()
    {
        output->render->rem_effect(&next_frame);
        output->render->rem_post(&draw);
        output->render->damage_whole();
    }

    bool covers(wf::output_t *other) const
    {
        return output == other;
    }
};

/** A bar kept out of sight, for as long as this lives. */
class late_bar_t
{
    std::weak_ptr<wf::view_interface_t> view;
    std::shared_ptr<wf::scene::view_2d_transformer_t> place;

  public:
    explicit late_bar_t(wayfire_view view) : view(view->weak_from_this())
    {
        place = std::make_shared<wf::scene::view_2d_transformer_t>(view);
        place->alpha = 0;
        view->get_transformed_node()->add_transformer(place, wf::TRANSFORMER_2D, TRANSFORMER_NAME);
        view->damage();
    }

    late_bar_t(const late_bar_t&) = delete;
    late_bar_t& operator =(const late_bar_t&) = delete;

    /** In sight, `hidden` of its height still below its place. */
    void rise(double hidden)
    {
        if (auto shown = view.lock())
        {
            shown->damage();
            place->alpha = 1;
            place->translation_y = float(hidden * height(shown.get()));
            shown->damage();
        }
    }

    ~late_bar_t()
    {
        if (auto shown = view.lock())
        {
            shown->damage();
            shown->get_transformed_node()->rem_transformer(TRANSFORMER_NAME);
            shown->damage();
        }
    }

  private:
    /** The room it takes at the screen's edge: its surface may be higher. */
    static double height(wf::view_interface_t *view)
    {
        const auto output = view->get_output();
        const auto bounds = view->get_bounding_box();
        if (!output)
        {
            return bounds.height;
        }
        const auto screen = output->get_relative_geometry();
        const auto free   = output->workarea->get_workarea();
        const double taken = screen.y + screen.height - (free.y + free.height);
        return taken > 0 ? taken : bounds.height;
    }
};

class plugin_t : public wf::plugin_interface_t
{
    wf::option_wrapper_t<std::string> rising_names{"session-start/rising"};
    wf::option_wrapper_t<wf::animation_description_t> rise_motion{"session-start/rise_motion"};
    wf::animation::simple_animation_t rise{rise_motion};
    std::vector<std::unique_ptr<late_bar_t>> bars, rising;
    wf::option_wrapper_t<wf::animation_description_t> motion{"session-start/motion"};
    wf::option_wrapper_t<double> scale{"session-start/scale"};
    wf::option_wrapper_t<std::string> backdrop{"session-start/backdrop"};
    wf::option_wrapper_t<int> desktop{"session-start/desktop"};
    wf::animation::simple_animation_t progress{motion};

    std::vector<std::unique_ptr<cover_t>> covers;
    bool wallpaper_there = false;
    bool panel_there = false;
    bool appearing = false;
    bool rise_begun = false;

    wf::wl_timer<false> settled;
    wf::wl_timer<false> waited_enough;
    wf::wl_timer<true> ending;

    void cover(wf::output_t *output)
    {
        // Here, so that no slide to it is seen through the backdrop.
        if (desktop < output->wset()->get_workspace_grid_size().width)
        {
            output->wset()->set_workspace({desktop, 0});
        }
        covers.push_back(std::make_unique<cover_t>(output, progress, scale, backdrop));
    }

    wf::signal::connection_t<wf::output_added_signal> on_screen = [=] (wf::output_added_signal *event)
    {
        cover(event->output);
    };

    wf::signal::connection_t<wf::output_pre_remove_signal> on_screen_gone =
        [=] (wf::output_pre_remove_signal *event)
    {
        covers.erase(std::remove_if(covers.begin(), covers.end(),
            [=] (auto& cover) { return cover->covers(event->output); }), covers.end());
    };

    wf::signal::connection_t<wf::view_mapped_signal> on_mapped = [=] (wf::view_mapped_signal *event)
    {
        const auto layer = wf::get_view_layer(event->view);
        wallpaper_there |= layer == wf::scene::layer::BACKGROUND;
        panel_there     |= layer == wf::scene::layer::TOP;
        // Every surface of the shell but the wallpaper, also one that only
        // passes by while the shell finds out which desktop it is on.
        const bool is_window = layer == wf::scene::layer::WORKSPACE;
        if (layer && !is_window && (layer != wf::scene::layer::BACKGROUND))
        {
            (rises(event->view) ? rising : bars).push_back(std::make_unique<late_bar_t>(event->view));
        }
        if (wallpaper_there && panel_there && !appearing)
        {
            appearing = true;
            settled.set_timeout(SETTLE_MS, [=] () { appear(); });
        }
    };

    void appear()
    {
        appearing = true;
        settled.disconnect();
        waited_enough.disconnect();
        on_screen.disconnect();
        progress.animate(0, 1);
        // Not from a screen's own drawing: one that is off draws nothing.
        ending.set_timeout(16, [=] ()
        {
            if (progress.running())
            {
                return true;
            }
            if (!covers.empty())
            {
                uncover();
            }
            return raise();
        });
    }

    bool rises(wayfire_view view) const
    {
        std::istringstream names{rising_names.value()};
        std::string name;
        while (names >> name)
        {
            if (name == view->get_app_id())
            {
                return true;
            }
        }
        return false;
    }

    /** One step of the bars' coming, after the desktop is there; whether more follow. */
    bool raise()
    {
        if (!rise_begun)
        {
            rise_begun = true;
            on_mapped.disconnect();
            bars.clear();
            rise.animate(1, 0);
        }
        const bool more = rise.running();
        for (auto& bar : rising)
        {
            bar->rise(rise);
        }
        if (!more)
        {
            rising.clear();
        }
        return more;
    }

    void uncover()
    {
        covers.clear();
        on_screen_gone.disconnect();
    }

  public:
    void init() override
    {
        if (!wf::get_core().get_all_views().empty())
        {
            return;
        }
        progress.set(0, 0);
        wf::get_core().output_layout->connect(&on_screen);
        wf::get_core().output_layout->connect(&on_screen_gone);
        wf::get_core().connect(&on_mapped);
        for (auto output : wf::get_core().output_layout->get_outputs())
        {
            cover(output);
        }
        waited_enough.set_timeout(LONGEST_WAIT_MS, [=] () { appear(); });
    }

    void fini() override
    {
        settled.disconnect();
        waited_enough.disconnect();
        ending.disconnect();
        on_mapped.disconnect();
        on_screen.disconnect();
        bars.clear();
        rising.clear();
        uncover();
    }
};
}

DECLARE_WAYFIRE_PLUGIN(session_start::plugin_t);
