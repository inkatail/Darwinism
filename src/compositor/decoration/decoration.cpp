#include <wayfire/output-layout.hpp>
#include <wayfire/output.hpp>
#include <wayfire/per-output-plugin.hpp>
#include <wayfire/plugin.hpp>
#include <wayfire/plugins/wm-actions-signals.hpp>
#include <wayfire/plugins/common/shared-core-data.hpp>
#include <wayfire/plugins/ipc/ipc-helpers.hpp>
#include <wayfire/plugins/ipc/ipc-method-repository.hpp>
#include <wayfire/seat.hpp>
#include <wayfire/signal-definitions.hpp>
#include <wayfire/txn/transaction-manager.hpp>
#include <wayfire/view.hpp>
#include <wayfire/workarea.hpp>
#include <wayfire/workspace-set.hpp>
#include <wayfire/matcher.hpp>

// Not through wlroots-full.hpp, which leaves it out unless the generated
// xdg-shell protocol header is present; wlroots 0.20 no longer needs it.
extern "C"
{
#include <wlr/types/wlr_xdg_decoration_v1.h>
}

#include <cstdlib>
#include <fstream>
#include <sstream>

#include "deco-subsurface.hpp"
#include "deco-theme.hpp"
#include "wayfire/core.hpp"
#include "wayfire/plugin.hpp"
#include "wayfire/signal-provider.hpp"
#include "wayfire/toplevel-view.hpp"
#include "wayfire/toplevel.hpp"

// An app can ask for a joined tool bar itself, in its desktop entry.
static bool app_asks_to_join(const std::string& app_id)
{
    const char *home = std::getenv("HOME");
    const char *data_dirs = std::getenv("XDG_DATA_DIRS");
    std::stringstream dirs(std::string(home ? home : "") + "/.local/share:" +
        (data_dirs ? data_dirs : "/usr/local/share:/usr/share"));

    std::string dir;
    while (std::getline(dirs, dir, ':'))
    {
        std::ifstream entry(dir + "/applications/" + app_id + ".desktop");
        std::string line;
        while (std::getline(entry, line))
        {
            if (line == "X-Darwinism-JoinedToolBar=true")
            {
                return true;
            }
        }
    }

    return false;
}

class wayfire_decoration : public wf::plugin_interface_t
{
    wf::view_matcher_t ignore_views{"themed-decoration/ignore_views"};
    wf::view_matcher_t forced_views{"themed-decoration/forced_views"};
    wf::view_matcher_t joined_views{"themed-decoration/joined_views"};
    wf::view_matcher_t no_fullscreen_views{"themed-decoration/no_fullscreen_views"};
    wf::view_matcher_t utility_views{"themed-decoration/utility_views"};
    wf::option_wrapper_t<std::string> theme_directory{"themed-decoration/theme"};
    wf::option_wrapper_t<std::string> preferred_mode{"core/preferred_decoration_mode"};
    wf::option_wrapper_t<bool> force_preferred_mode{"workarounds/force_preferred_decoration_mode"};
    wf::option_wrapper_t<std::string> style_apps{"themed-decoration/style_apps"};
    std::string looks_in_use;

    /** What frames are made from: a change of it needs new ones. */
    std::string wanted_looks()
    {
        return std::string(theme_directory) + "\n" + std::string(style_apps);
    }

    /** The style that `style_apps` ("STYLE=APP_ID;STYLE=APP_ID") gives a program's windows. */
    std::string style_of(const std::string& app_id)
    {
        std::istringstream entries{std::string(style_apps)};
        std::string entry;
        while (std::getline(entries, entry, ';'))
        {
            const size_t equals = entry.find('=');
            if ((equals != std::string::npos) && (entry.substr(equals + 1) == app_id))
            {
                return entry.substr(0, equals);
            }
        }

        return "";
    }

    wf::shared_data::ref_ptr_t<wf::ipc::method_repository_t> ipc_repo;
    std::vector<wf::ipc::client_interface_t*> watchers;
    bool last_hover_state = false;

    void broadcast_hover_state()
    {
        bool any_hovered = false;
        for (auto& view : wf::get_core().get_all_views())
        {
            auto toplevel = wf::toplevel_cast(view);
            if (!toplevel || !toplevel->is_mapped() || !toplevel->toplevel()->current().fullscreen)
            {
                continue;
            }
            if (auto deco = toplevel->toplevel()->get_data<wf::simple_decorator_t>())
            {
                if (deco->is_fullscreen_bar_hovered())
                {
                    any_hovered = true;
                    break;
                }
            }
        }

        if (any_hovered == last_hover_state)
        {
            return;
        }
        last_hover_state = any_hovered;
        if (watchers.empty())
        {
            return;
        }
        wf::json_t msg;
        msg["event"] = "fullscreen-titlebar-hover";
        msg["hovered"] = any_hovered;
        for (auto *client : watchers)
        {
            client->send_json(msg);
        }
    }

    wf::ipc::method_callback_full on_watch = [=] (const wf::json_t&, wf::ipc::client_interface_t *client)
    {
        if (std::find(watchers.begin(), watchers.end(), client) == watchers.end())
        {
            watchers.push_back(client);
            wf::json_t msg;
            msg["event"] = "fullscreen-titlebar-hover";
            msg["hovered"] = last_hover_state;
            client->send_json(msg);
        }
        return wf::ipc::json_ok();
    };

    wf::ipc::method_callback on_set_fullscreen_bar = [=] (const wf::json_t& data)
    {
        const std::string output_name = wf::ipc::json_get_optional_string(data, "output").value_or("");
        const bool shown = wf::ipc::json_get_optional_bool(data, "shown").value_or(false);
        const double panel_height = wf::ipc::json_get_optional_double(data, "panel_height").value_or(0.0);
        const int duration_ms = int(wf::ipc::json_get_optional_int64(data, "duration_ms").value_or(0));
        const std::string curve = wf::ipc::json_get_optional_string(data, "curve").value_or("ease-in-out");

        wf::output_t *out = nullptr;
        if (!output_name.empty())
        {
            out = wf::get_core().output_layout->find_output(output_name);
        }
        if (!out)
        {
            out = wf::get_core().seat->get_active_output();
        }
        if (!out)
        {
            return wf::ipc::json_error("unknown output");
        }

        auto wset = out->wset();
        const auto cur_ws = wset->get_current_workspace();
        for (auto& view : wset->get_views(wf::WSET_MAPPED_ONLY))
        {
            auto deco = view->toplevel()->get_data<wf::simple_decorator_t>();
            if (!deco)
            {
                continue;
            }
            const bool on_current = (wset->get_view_main_workspace(view) == cur_ws);
            const bool want_bar = shown && on_current && view->toplevel()->current().fullscreen;
            deco->set_fullscreen_reveal(want_bar, panel_height, duration_ms, curve);
        }
        broadcast_hover_state();
        return wf::ipc::json_ok();
    };

    // {"pid": N, "enabled": false} greys the close button of a program's own
    // windows, as OS X does for a window with a sheet.
    wf::ipc::method_callback on_set_close_enabled = [=] (const wf::json_t& data)
    {
        const auto wanted = wf::ipc::json_get_optional_int64(data, "pid");
        const bool enabled = wf::ipc::json_get_optional_bool(data, "enabled").value_or(true);
        if (!wanted)
        {
            return wf::ipc::json_error("pid is missing");
        }

        for (auto& view : wf::get_core().get_all_views())
        {
            auto toplevel = wf::toplevel_cast(view);
            if (!toplevel || !toplevel->is_mapped() || toplevel->parent || !toplevel->get_client())
            {
                continue;
            }

            pid_t pid = 0;
            wl_client_get_credentials(toplevel->get_client(), &pid, nullptr, nullptr);
            auto deco = toplevel->toplevel()->get_data<wf::simple_decorator_t>();
            if (deco && (pid == *wanted))
            {
                deco->set_close_enabled(enabled);
            }
        }
        return wf::ipc::json_ok();
    };

    wf::signal::connection_t<wf::ipc::client_disconnected_signal> on_client_disconnected =
        [=] (wf::ipc::client_disconnected_signal *ev)
    {
        watchers.erase(std::remove(watchers.begin(), watchers.end(), ev->client), watchers.end());
    };

    wf::signal::connection_t<wf::view_unmapped_signal> on_view_unmapped =
        [=] (wf::view_unmapped_signal*)
    {
        broadcast_hover_state();
    };

    // Frames are remade after the whole reload, not on the theme option
    // alone, or they would take the old button side and order.
    wf::signal::connection_t<wf::reload_config_signal> on_config_reloaded =
        [=] (wf::reload_config_signal*)
    {
        if (wanted_looks() != looks_in_use)
        {
            looks_in_use = wanted_looks();
            redecorate_all_views();
        }
    };

    // A theme re-imported while the session runs replaces theme.toml on disk;
    // the frames in memory keep the old artwork until they are made anew.
    wf::ipc::method_callback on_reload_theme = [=] (const wf::json_t&)
    {
        wf::decor::forget_shared_themes();
        redecorate_all_views();
        return wf::ipc::json_ok();
    };

    wf::signal::connection_t<wf::txn::new_transaction_signal> on_new_tx =
        [=] (wf::txn::new_transaction_signal *ev)
    {
        // For each transaction, we need to consider what happens with participating views
        for (const auto& obj : ev->tx->get_objects())
        {
            if (auto toplevel = std::dynamic_pointer_cast<wf::toplevel_t>(obj))
            {
                // First check whether the toplevel already has decoration
                // In that case, we should just set the correct margins
                if (auto deco = toplevel->get_data<wf::simple_decorator_t>())
                {
                    toplevel->pending().margins = deco->get_margins(toplevel->pending());
                    continue;
                }

                // Second case: the view is already mapped, or the transaction does not map it.
                // The view is not being decorated, so nothing to do here.
                if (toplevel->current().mapped || !toplevel->pending().mapped)
                {
                    continue;
                }

                // Third case: the transaction will map the toplevel.
                auto view = wf::find_view_for_toplevel(toplevel);
                wf::dassert(view != nullptr, "Mapping a toplevel means there must be a corresponding view!");
                if (should_decorate_view(view))
                {
                    adjust_new_decorations(view);
                }
            }
        }
    };

    wf::signal::connection_t<wf::view_decoration_state_updated_signal> on_decoration_state_changed =
        [=] (wf::view_decoration_state_updated_signal *ev)
    {
        update_view_decoration(ev->view);
    };

    // allows criteria containing maximized or floating check
    wf::signal::connection_t<wf::view_tiled_signal> on_view_tiled =
        [=] (wf::view_tiled_signal *ev)
    {
        update_view_decoration(ev->view);
    };

    // A utility panel has no Miniaturizable bit: whatever asks for it, the
    // button, a key binding or the dock, it stays where it is.
    wf::signal::connection_t<wf::view_minimize_request_signal> on_minimize_request =
        [=] (wf::view_minimize_request_signal *ev)
    {
        if (ev->state && utility_views.matches(ev->view))
        {
            ev->carried_out = true;
        }
    };

    wf::signal::connection_t<wf::output_added_signal> on_output_added =
        [=] (wf::output_added_signal *ev)
    {
        ev->output->connect(&on_minimize_request);
    };

    // It also floats over ordinary windows (NSModalPanelWindowLevel), which
    // wm-actions looks after.
    wf::signal::connection_t<wf::view_mapped_signal> on_panel_mapped =
        [=] (wf::view_mapped_signal *ev)
    {
        if (ev->view->get_output() && toplevel_cast(ev->view) && utility_views.matches(ev->view))
        {
            wf::wm_actions_set_above_state_signal above;
            above.view  = ev->view;
            above.above = true;
            ev->view->get_output()->emit(&above);
        }
    };

  public:
    void init() override
    {
        for (auto *output : wf::get_core().output_layout->get_outputs())
        {
            output->connect(&on_minimize_request);
        }
        wf::get_core().output_layout->connect(&on_output_added);
        wf::get_core().connect(&on_panel_mapped);
        wf::get_core().connect(&on_decoration_state_changed);
        wf::get_core().tx_manager->connect(&on_new_tx);
        wf::get_core().connect(&on_view_tiled);
        looks_in_use = wanted_looks();
        wf::get_core().connect(&on_config_reloaded);
        wf::get_core().connect(&on_view_unmapped);
        ipc_repo->register_method("themed-decoration/watch", on_watch);
        ipc_repo->register_method("themed-decoration/set-fullscreen-bar", on_set_fullscreen_bar);
        ipc_repo->register_method("themed-decoration/reload-theme", on_reload_theme);
        ipc_repo->register_method("themed-decoration/set-close-enabled", on_set_close_enabled);
        ipc_repo->connect(&on_client_disconnected);

        for (auto& view : wf::get_core().get_all_views())
        {
            update_view_decoration(view);
        }
    }

    /**
     * A frame reads its theme only when it is made, so a theme change needs
     * every decorated window to get a new frame.
     */
    void redecorate_all_views()
    {
        for (auto& view : wf::get_core().get_all_views())
        {
            auto toplevel = wf::toplevel_cast(view);
            if (!toplevel || !is_toplevel_decorated(toplevel->toplevel()))
            {
                continue;
            }

            remove_decoration(toplevel);
            adjust_new_decorations(toplevel);
            wf::get_core().tx_manager->schedule_object(toplevel->toplevel());
        }
    }

    void fini() override
    {
        on_view_unmapped.disconnect();
        on_client_disconnected.disconnect();
        ipc_repo->unregister_method("themed-decoration/set-fullscreen-bar");
        ipc_repo->unregister_method("themed-decoration/reload-theme");
        ipc_repo->unregister_method("themed-decoration/set-close-enabled");
        ipc_repo->unregister_method("themed-decoration/watch");
        watchers.clear();
        for (auto view : wf::get_core().get_all_views())
        {
            if (auto toplevel = wf::toplevel_cast(view))
            {
                remove_decoration(toplevel);
                wf::get_core().tx_manager->schedule_object(toplevel->toplevel());
            }
        }
    }

    bool ignore_decoration_of_view(wayfire_view view)
    {
        return ignore_views.matches(view);
    }

    bool force_decoration_of_view(wayfire_view view)
    {
        return forced_views.matches(view);
    }

    bool should_decorate_view(wayfire_toplevel_view view)
    {
        return !ignore_decoration_of_view(view) &&
               (force_decoration_of_view(view) || wants_server_side(view));
    }

    /**
     * Wayfire counts a window as server-side until it has agreed a decoration
     * mode, and learns the agreed mode only after the commit that agreed it,
     * which is also the commit that shows the window. A window told to draw
     * its own frame would get ours until then, and its first configures would
     * be our frame's size short; Discord shown again from the tray never
     * answers that, so it never appears. So the window's xdg-decoration state
     * decides: the agreed mode, or else the mode Wayfire is about to send,
     * chosen as Wayfire's xdg-decoration handler chooses it.
     */
    bool wants_server_side(wayfire_toplevel_view view)
    {
        wlr_xdg_toplevel_decoration_v1 *decoration;
        wl_list_for_each(decoration, &wf::get_core().protocols.xdg_decorator->decorations, link)
        {
            if (decoration->toplevel->base->data != static_cast<wf::view_interface_t*>(view.get()))
            {
                continue;
            }

            auto mode = decoration->current.mode;
            if (mode != WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_NONE)
            {
                return mode == WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE;
            }

            mode = decoration->requested_mode;
            if ((mode == WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_NONE) || force_preferred_mode)
            {
                mode = (std::string(preferred_mode) == "server") ?
                    WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE :
                    WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE;
            }

            return mode == WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE;
        }

        return view->should_be_decorated();
    }

    void adjust_new_decorations(wayfire_toplevel_view view)
    {
        auto toplevel = view->toplevel();

        toplevel->store_data(std::make_unique<wf::simple_decorator_t>(view,
            joined_views.matches(view) || app_asks_to_join(view->get_app_id()),
            no_fullscreen_views.matches(view),
            utility_views.matches(view),
            style_of(view->get_app_id()),
            [this] (bool) { broadcast_hover_state(); }));
        auto deco     = toplevel->get_data<wf::simple_decorator_t>();
        auto& pending = toplevel->pending();
        pending.margins = deco->get_margins(pending);

        if (!pending.fullscreen && !pending.tiled_edges)
        {
            pending.geometry = wf::expand_geometry_by_margins(pending.geometry, pending.margins);
            if (view->get_output())
            {
                pending.geometry = wf::clamp(pending.geometry, view->get_output()->workarea->get_workarea());
            }
        }
    }

    void remove_decoration(wayfire_toplevel_view view)
    {
        view->toplevel()->erase_data<wf::simple_decorator_t>();
        auto& pending = view->toplevel()->pending();
        if (!pending.fullscreen && !pending.tiled_edges)
        {
            pending.geometry = wf::shrink_geometry_by_margins(pending.geometry, pending.margins);
        }

        pending.margins = {0, 0, 0, 0};
    }

    bool is_toplevel_decorated(const std::shared_ptr<wf::toplevel_t>& toplevel)
    {
        return toplevel->has_data<wf::simple_decorator_t>();
    }

    void update_view_decoration(wayfire_view view)
    {
        if (auto toplevel = wf::toplevel_cast(view))
        {
            const bool wants_decoration = should_decorate_view(toplevel);
            if (wants_decoration != is_toplevel_decorated(toplevel->toplevel()))
            {
                if (wants_decoration)
                {
                    adjust_new_decorations(toplevel);
                } else
                {
                    remove_decoration(toplevel);
                }

                wf::get_core().tx_manager->schedule_object(toplevel->toplevel());
            }
        }
    }
};

DECLARE_WAYFIRE_PLUGIN(wayfire_decoration);
