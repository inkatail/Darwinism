// The plugin "themed-open-close": registers the effects "pop" and "return"
// with Wayfire's animate plugin, which runs one as a window opens (and
// backwards as one closes). animate's open_animation and close_animation
// options pick them. "return" is for closing: a window goes back into the icon
// it came out of, a fading one fades, and any other is gone at once.
//
// A popping window grows to its size from a little smaller while it fades
// in, as new windows have opened on OS X since 10.7. Wayfire's own "zoom"
// starts from a third of the size, which reads as a jump more than a pop.
//
// The theme may keep it to some programs, as OS X does to windows of documents
// (docs/re/APPKIT_FACTS.md, "Windows opening"); others only fade or are there
// at once. And a window may grow out of the icon it was opened from: whoever
// opens it names the icon's place first, with "themed-open-close/open-from".

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <sstream>
#include <string>

#include <wayfire/core.hpp>
#include <wayfire/output.hpp>
#include <wayfire/plugin.hpp>
#include <wayfire/plugins/animate/animate.hpp>
#include <wayfire/plugins/common/shared-core-data.hpp>
#include <wayfire/plugins/ipc/ipc-helpers.hpp>
#include <wayfire/plugins/ipc/ipc-method-repository.hpp>
#include <wayfire/seat.hpp>
#include <wayfire/toplevel-view.hpp>
#include <wayfire/util.hpp>
#include <wayfire/view-transform.hpp>
#include <wayfire/view.hpp>

namespace themed_open_close
{
const std::string TRANSFORMER_NAME = "themed-open-close-pop";

// Where a window's growth starts, as a share of its size.
const double POP_START_SCALE = 0.85;

const std::string OPEN_FROM_METHOD = "themed-open-close/open-from";

// How long a named place waits for its window.
const int PLACE_KEPT_MS = 3000;

/** The icon a window was opened from, in the coordinates of its screen. */
struct origin_t : public wf::custom_data_t
{
    explicit origin_t(wf::geometry_t place) : place(place) {}
    wf::geometry_t place;
};

enum class style_t
{
    POP,
    FADE,
    AT_ONCE,
};

/** What the effects ask of the plugin. */
struct wishes_t
{
    wf::option_wrapper_t<std::string> popping{"themed-open-close/popping"};
    wf::option_wrapper_t<std::string> fading{"themed-open-close/fading"};
    // For a window out of an icon: the least time, and how much is added for a long way.
    wf::option_wrapper_t<int> from_icon_ms{"themed-open-close/from_icon_ms"};
    wf::option_wrapper_t<int> from_far_icon_ms{"themed-open-close/from_far_icon_ms"};
    std::optional<wf::geometry_t> place;

    static bool names(const std::string& list, const std::string& wanted)
    {
        std::istringstream names{list};
        std::string name;
        while (names >> name)
        {
            if (name == wanted)
            {
                return true;
            }
        }
        return false;
    }

    style_t style_of(wayfire_view view) const
    {
        const auto window = wf::toplevel_cast(view);
        if (names(fading, view->get_app_id()))
        {
            return style_t::FADE;
        }
        // Without a list all pop; a dialog does in any program.
        const std::string list = popping;
        return list.empty() || (window && window->parent) || names(list, view->get_app_id()) ? style_t::POP
                                                                                            : style_t::AT_ONCE;
    }

    /** Longer the farther the corners travel (docs/re/RE_SPEC_Finder.md, "A window opens"). */
    int duration(const wf::geometry_t& from, const wf::geometry_t& to) const
    {
        const double left = to.x - from.x, top = to.y - from.y;
        const double right = left + to.width - from.width, bottom = top + to.height - from.height;
        const double way = std::hypot(top, right) + std::hypot(left, top) + std::hypot(bottom, left) +
            std::hypot(right, bottom);
        return from_icon_ms + int(from_far_icon_ms * std::clamp((way - 1700) / 4000, 0.0, 1.0));
    }
};

/** The effect's clock, with the two things it moves. */
class pop_progress_t : public wf::animation::duration_t
{
  public:
    using duration_t::duration_t;
    wf::animation::timed_transition_t scale{*this};
    wf::animation::timed_transition_t alpha{*this};
};

/** One run of "pop" on one window, in the form the animate plugin wants. */
class pop_animation_t : public wf::animate::animation_base_t
{
  public:
    pop_animation_t(std::shared_ptr<wishes_t> wishes, bool pops) : wishes(wishes), pops(pops) {}

    void init(wayfire_view view, wf::animation_description_t duration, wf::animate::animation_type type) override
    {
        this->view = view;
        const bool opens = !(type & WF_ANIMATE_HIDING_ANIMATION);
        if (opens && wishes->place && wf::toplevel_cast(view))
        {
            view->store_data(std::make_unique<origin_t>(*wishes->place));
            wishes->place.reset();
        }
        style = wishes->style_of(view);
        if (style == style_t::POP && !pops)
        {
            style = style_t::AT_ONCE;
        }
        const auto origin = view->get_data<origin_t>();
        const auto window = wf::toplevel_cast(view);
        if (origin && window)
        {
            icon = origin->place;
            frame = window->get_geometry();
            duration = {wishes->duration(*icon, frame), wf::animation::smoothing::linear, "linear"};
        }
        else if (style == style_t::AT_ONCE)
        {
            return;
        }
        // The transitions are made anew for the new clock, not copied with it.
        progress = pop_progress_t(wf::create_option<wf::animation_description_t>(duration));
        progress.scale = wf::animation::timed_transition_t(progress, icon ? 0 : POP_START_SCALE, 1);
        progress.alpha = wf::animation::timed_transition_t(progress, 0, 1);
        if (!opens)
        {
            progress.scale.flip();
            progress.alpha.flip();
        }
        progress.start();

        // Scaled about the window's middle: the transformer's default.
        view->get_transformed_node()->add_transformer(
            std::make_shared<wf::scene::view_2d_transformer_t>(view), wf::TRANSFORMER_HIGHLEVEL, TRANSFORMER_NAME);
    }

    bool step() override
    {
        auto transformer =
            view->get_transformed_node()->get_transformer<wf::scene::view_2d_transformer_t>(TRANSFORMER_NAME);
        if (!transformer)
        {
            return false;
        }

        if (icon)
        {
            // Half a cosine wave, and not see-through.
            const double part = 0.5 - 0.5 * std::cos(double(progress.scale) * M_PI);
            transformer->scale_x = float(between(icon->width, frame.width, part) / std::max<double>(1, frame.width));
            transformer->scale_y =
                float(between(icon->height, frame.height, part) / std::max<double>(1, frame.height));
            // By the middles, about which it is scaled.
            transformer->translation_x = float((1 - part) * (middle(icon->x, icon->width) -
                middle(frame.x, frame.width)));
            transformer->translation_y = float((1 - part) * (middle(icon->y, icon->height) -
                middle(frame.y, frame.height)));
            return progress.running();
        }
        const float scale = style == style_t::POP ? float(progress.scale) : 1;
        transformer->scale_x = scale;
        transformer->scale_y = scale;
        transformer->alpha = float(progress.alpha);
        return progress.running();
    }

    void reverse() override { progress.reverse(); }

    ~pop_animation_t() override
    {
        if (view)
        {
            view->get_transformed_node()->rem_transformer(TRANSFORMER_NAME);
        }
    }

  private:
    std::shared_ptr<wishes_t> wishes;
    bool pops;
    wayfire_view view;
    pop_progress_t progress;
    style_t style = style_t::POP;
    std::optional<wf::geometry_t> icon;
    wf::geometry_t frame{};

    static double between(double from, double to, double part) { return from + (to - from) * part; }
    static double middle(double start, double length) { return start + length / 2; }
};

class plugin_t : public wf::plugin_interface_t
{
    wf::option_wrapper_t<wf::animation_description_t> pop_duration{"themed-open-close/pop_duration"};
    wf::option_wrapper_t<wf::animation_description_t> return_duration{"themed-open-close/return_duration"};

    wf::shared_data::ref_ptr_t<wf::animate::animate_effects_registry_t> effects;
    wf::shared_data::ref_ptr_t<wf::ipc::method_repository_t> repo;
    std::shared_ptr<wishes_t> wishes = std::make_shared<wishes_t>();
    wf::wl_timer<false> forget;

    // {"x", "y", "width", "height"}, in the coordinates of a screen, or with
    // "in-window" in those of the window that has the keyboard.
    wf::ipc::method_callback on_open_from = [=](const wf::json_t& data) -> wf::json_t {
        if (wishes->from_icon_ms <= 0)
        {
            return wf::ipc::json_ok();
        }
        wf::geometry_t place{};
        place.x = wf::ipc::json_get_double(data, "x");
        place.y = wf::ipc::json_get_double(data, "y");
        place.width = wf::ipc::json_get_double(data, "width");
        place.height = wf::ipc::json_get_double(data, "height");
        if (wf::ipc::json_get_optional_bool(data, "in-window").value_or(false))
        {
            const auto window = wf::toplevel_cast(wf::get_core().seat->get_active_view());
            if (!window)
            {
                return wf::ipc::json_error("no window has the keyboard");
            }
            place.x += window->get_geometry().x;
            place.y += window->get_geometry().y;
        }
        wishes->place = place;
        forget.set_timeout(PLACE_KEPT_MS, [=] { wishes->place.reset(); });
        return wf::ipc::json_ok();
    };

    void add_effect(const std::string& name, bool pops, wf::option_wrapper_t<wf::animation_description_t>& duration)
    {
        effects->register_effect(
            name, wf::animate::effect_description_t{
                      .generator = [=] { return std::make_unique<pop_animation_t>(wishes, pops); },
                      .default_duration = [&duration] { return duration.value(); },
                  });
    }

  public:
    void init() override
    {
        repo->register_method(OPEN_FROM_METHOD, on_open_from);
        add_effect("pop", true, pop_duration);
        add_effect("return", false, return_duration);
    }

    void fini() override
    {
        forget.disconnect();
        repo->unregister_method(OPEN_FROM_METHOD);
        effects->unregister_effect("pop");
        effects->unregister_effect("return");
    }
};
} // namespace themed_open_close

DECLARE_WAYFIRE_PLUGIN(themed_open_close::plugin_t);
