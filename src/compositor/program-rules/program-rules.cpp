// The plugin "program-rules": what the dock's menus need to know and set
// about whole programs.
//
// IPC:
//   program-rules/hung    answers {"app-ids": [...]}: the programs that have
//                         left a ping unanswered for a while. Every call also
//                         pings the programs that owe no answer, so the shell
//                         calls it repeatedly while it wants to know. X11
//                         programs are asked with _NET_WM_PING; one that has
//                         never answered does not know it and is not listed.
//   program-rules/assign  {"programs": {app-id: desktop}}: the desktops the
//                         windows of programs belong to, counted from 0 along
//                         the row, or -1 for all of them; or
//                         {"output": name, "desktop": desktop} for one on that
//                         screen, while it is connected. Replaces what was
//                         assigned before; open windows move at once, new
//                         ones as they open.
//   program-rules/open-at {"pid": pid, "left": x, "bottom": y, "shadow": [left,
//                         top, right, bottom]}: where the next window of a
//                         process opens, from the lower left corner of its
//                         screen; moved to where all of it shows. The shadow
//                         is what the program draws around it, and may hang over.
//
// The first `windowless_desktops` of the row (the Dashboard) take no windows:
// one that opens there goes to the desktop shown before, and the view with it.

#include <algorithm>
#include <array>
#include <chrono>
#include <map>
#include <memory>
#include <set>
#include <string>

extern "C"
{
#include <wlr/types/wlr_xdg_shell.h>
}

#include <wayfire/core.hpp>
#include <wayfire/nonstd/wlroots-full.hpp>
#include <wayfire/nonstd/wlroots.hpp>
#include <wayfire/option-wrapper.hpp>
#include <wayfire/output.hpp>
#include <wayfire/output-layout.hpp>
#include <wayfire/plugin.hpp>
#include <wayfire/plugins/common/shared-core-data.hpp>
#include <wayfire/plugins/ipc/ipc-helpers.hpp>
#include <wayfire/plugins/ipc/ipc-method-repository.hpp>
#include <wayfire/signal-definitions.hpp>
#include <wayfire/workarea.hpp>
#include <wayfire/toplevel-view.hpp>
#include <wayfire/util.hpp>
#include <wayfire/view.hpp>
#include <wayfire/workspace-set.hpp>

namespace program_rules
{
const std::string HUNG_METHOD   = "program-rules/hung";
const std::string ASSIGN_METHOD = "program-rules/assign";
const std::string OPEN_AT_METHOD = "program-rules/open-at";

using steady_clock_t = std::chrono::steady_clock;
// A program busy for a moment is not a hung one.
constexpr auto HUNG_AFTER = std::chrono::milliseconds(2000);

constexpr int ALL_DESKTOPS = -1;

struct wish_t
{
    int desktop = 0;
    // Empty for the screen the window opens on.
    std::string output;
};

class plugin_t : public wf::plugin_interface_t
{
    wf::shared_data::ref_ptr_t<wf::ipc::method_repository_t> repo;

    // The unanswered pings, by serial (wlroots clears a client's serial as
    // the answer comes), and since when.
    std::map<uint32_t, steady_clock_t::time_point> pings;

#if WF_HAS_XWAYLAND
    // One X11 window's ping, by window. wlroots gives up after a while, which
    // looks the same as an answer but for the signal.
    struct x11_ping_t
    {
        bool waiting = false;
        bool gave_up = false;
        // It has answered before: others may not know the question.
        bool answers = false;
        steady_clock_t::time_point since;
        wf::wl_listener_wrapper on_give_up;
    };
    std::map<uint32_t, std::unique_ptr<x11_ping_t>> x11_pings;

    /** Asks an X11 window, and tells whether it has been silent for too long. */
    bool x11_hangs(uint32_t id, wlr_xwayland_surface *window, steady_clock_t::time_point now)
    {
        auto& ping = x11_pings[id];
        if (!ping)
        {
            ping = std::make_unique<x11_ping_t>();
            ping->on_give_up.set_callback([state = ping.get()] (void*) { state->gave_up = true; });
            ping->on_give_up.connect(&window->events.ping_timeout);
        }

        if (ping->waiting && !window->pinging && !ping->gave_up)
        {
            ping->waiting = false;
            ping->answers = true;
        }

        if (!ping->waiting || ping->gave_up)
        {
            // Asked again after giving up, it has still been silent since then.
            if (!ping->waiting)
            {
                ping->since = now;
            }

            ping->waiting = true;
            ping->gave_up = false;
            wlr_xwayland_surface_ping(window);
        }

        return ping->answers && (now - ping->since >= HUNG_AFTER);
    }

#endif

    struct corner_t
    {
        int left;
        int bottom;
        // Left, top, right, bottom.
        std::array<int, 4> shadow;
    };
    // By process; each is for one window.
    std::map<pid_t, corner_t> corners;

    wf::ipc::method_callback on_open_at = [=] (const wf::json_t& data)
    {
        const auto pid = wf::ipc::json_get_uint64(data, "pid");
        corner_t corner{(int)wf::ipc::json_get_int64(data, "left"), (int)wf::ipc::json_get_int64(data, "bottom"), {}};
        if (data.has_member("shadow") && data["shadow"].is_array() && (data["shadow"].size() == corner.shadow.size()))
        {
            for (size_t side = 0; side < corner.shadow.size(); ++side)
            {
                corner.shadow[side] = data["shadow"][side].as_int();
            }
        }

        corners[pid] = corner;
        return wf::ipc::json_ok();
    };

    void put_at_corner(wayfire_toplevel_view window)
    {
        pid_t pid = 0;
        if (auto client = window->get_client())
        {
            wl_client_get_credentials(client, &pid, nullptr, nullptr);
        }

        const auto corner = corners.find(pid);
        if (corner == corners.end())
        {
            return;
        }

        if (auto output = window->get_output())
        {
            auto frame = window->get_pending_geometry();
            const auto [left, top, right, bottom] = corner->second.shadow;
            frame.width  -= left + right;
            frame.height -= top + bottom;
            const auto area  = output->workarea->get_workarea();
            const auto fit   = [] (double wanted, double least, double most)
            {
                return std::max(least, std::min(wanted, most));
            };
            const double wanted = output->get_relative_geometry().height - corner->second.bottom - frame.height;
            window->move(fit(corner->second.left, area.x, area.x + area.width - frame.width) - left,
                fit(wanted, area.y, area.y + area.height - frame.height) - top);
        }

        corners.erase(corner);
    }

    std::map<std::string, wish_t> assigned;
    // Windows this plugin made to show on every desktop.
    std::set<uint32_t> made_sticky;
    std::map<uint32_t, wf::wl_idle_call> arrivals;

    wf::option_wrapper_t<int> windowless_desktops{"program-rules/windowless_desktops"};
    // The last desktop with windows each output showed.
    std::map<wf::output_t*, int> last_desktop;

    wf::ipc::method_callback on_hung = [=] (const wf::json_t&)
    {
        const auto now = steady_clock_t::now();
        std::map<uint32_t, steady_clock_t::time_point> still_waiting;
        std::set<std::string> hung;
        for (auto& view : wf::get_core().get_all_views())
        {
            wlr_surface *surface = view->is_mapped() ? view->get_wlr_surface() : nullptr;
#if WF_HAS_XWAYLAND
            if (auto *x11_window = surface ? wlr_xwayland_surface_try_from_wlr_surface(surface) : nullptr)
            {
                if (!x11_window->override_redirect && x11_hangs(view->get_id(), x11_window, now))
                {
                    hung.insert(view->get_app_id());
                }

                continue;
            }

#endif
            wlr_xdg_surface *window =
                surface ? wlr_xdg_surface_try_from_wlr_surface(surface) : nullptr;
            if (!window || !window->client)
            {
                continue;
            }

            if (window->client->ping_serial == 0)
            {
                wlr_xdg_surface_ping(window);
            }

            const uint32_t serial = window->client->ping_serial;
            const auto known = pings.find(serial);
            const auto since = (known != pings.end()) ? known->second : now;
            still_waiting[serial] = since;
            if ((serial != 0) && (now - since >= HUNG_AFTER))
            {
                hung.insert(view->get_app_id());
            }
        }

        pings = std::move(still_waiting);

        wf::json_t names = wf::json_t::array();
        for (const std::string& app_id : hung)
        {
            names.append(app_id);
        }

        wf::json_t answer = wf::ipc::json_ok();
        answer["app-ids"] = names;
        return answer;
    };

    /** Brings a window out of the desktops that take none. */
    void leave_windowless(wayfire_toplevel_view window)
    {
        auto desktops = window->get_wset();
        if (!desktops || window->parent || window->sticky)
        {
            return;
        }

        const int first  = windowless_desktops;
        const int count  = desktops->get_workspace_grid_size().width;
        const auto place = desktops->get_view_main_workspace(window);
        if ((place.x >= first) || (first >= count))
        {
            return;
        }

        const auto last = last_desktop.find(window->get_output());
        const wf::point_t wanted{
            std::clamp((last != last_desktop.end()) ? last->second : first, first, count - 1), place.y};
        desktops->move_to_workspace(window, wanted);
        if (window->activated && (desktops->get_current_workspace() == place))
        {
            desktops->request_workspace(wanted);
        }
    }

    /** Puts a window where its program belongs. */
    void place(wayfire_toplevel_view window, bool follow)
    {
        const auto wish = assigned.find(window->get_app_id());
        const uint32_t id = window->get_id();
        const bool everywhere = (wish != assigned.end()) && (wish->second.desktop == ALL_DESKTOPS);
        if (everywhere != (made_sticky.count(id) > 0))
        {
            window->set_sticky(everywhere);
            if (everywhere)
            {
                made_sticky.insert(id);
            } else
            {
                made_sticky.erase(id);
            }
        }

        if ((wish == assigned.end()) || everywhere || window->parent)
        {
            return;
        }

        if (!wish->second.output.empty())
        {
            wf::output_t *output = wf::get_core().output_layout->find_output(wish->second.output);
            if (!output)
            {
                return;
            }

            if (output != window->get_output())
            {
                wf::move_view_to_output(window, output, true);
            }
        }

        auto desktops = window->get_wset();
        if (!desktops)
        {
            return;
        }

        const wf::dimensions_t grid = desktops->get_workspace_grid_size();
        const wf::point_t wanted{std::min(wish->second.desktop, grid.width - 1),
            desktops->get_current_workspace().y};
        if (desktops->get_view_main_workspace(window) != wanted)
        {
            desktops->move_to_workspace(window, wanted);
        }

        // A program that opens a window comes forward, on its own desktop.
        if (follow && window->activated && (desktops->get_current_workspace() != wanted))
        {
            desktops->request_workspace(wanted);
        }
    }

    wf::ipc::method_callback on_assign = [=] (const wf::json_t& data)
    {
        if (!data.has_member("programs") || !data["programs"].is_object())
        {
            return wf::ipc::json_error("Missing \"programs\"");
        }

        std::map<std::string, wish_t> wishes;
        for (const std::string& app_id : data["programs"].get_member_names())
        {
            const wf::json_t given = data["programs"][app_id];
            const bool names_output =
                given.is_object() && given.has_member("output") && given["output"].is_string() &&
                given.has_member("desktop");
            wf::json_t desktop = given;
            if (names_output)
            {
                desktop = given["desktop"];
            }

            if (!desktop.is_int() || (desktop.as_int() < ALL_DESKTOPS))
            {
                return wf::ipc::json_error("A desktop is a number from -1");
            }

            wishes[app_id] = {desktop.as_int(), names_output ? given["output"].as_string() : std::string()};
        }

        assigned = std::move(wishes);
        for (auto& view : wf::get_core().get_all_views())
        {
            if (auto window = wf::toplevel_cast(view); window && window->is_mapped())
            {
                place(window, false);
            }
        }

        return wf::ipc::json_ok();
    };

    wf::signal::connection_t<wf::view_mapped_signal> on_mapped = [=] (wf::view_mapped_signal *event)
    {
        auto window = wf::toplevel_cast(event->view);
#if WF_HAS_XWAYLAND
        // Asked once while it surely works, to learn whether it answers.
        wlr_surface *surface = window ? window->get_wlr_surface() : nullptr;
        auto *x11_window = surface ? wlr_xwayland_surface_try_from_wlr_surface(surface) : nullptr;
        if (x11_window && !x11_window->override_redirect)
        {
            x11_hangs(window->get_id(), x11_window, steady_clock_t::now());
        }

#endif
        if (!window || (corners.empty() && (assigned.count(window->get_app_id()) == 0) && (windowless_desktops == 0)))
        {
            return;
        }

        // After the plugins that place and focus new windows.
        const uint32_t id = window->get_id();
        std::weak_ptr<wf::view_interface_t> opened = window->weak_from_this();
        arrivals[id].run_once([=] ()
        {
            auto still_open = wf::toplevel_cast(wayfire_view(opened.lock().get()));
            if (still_open && still_open->is_mapped())
            {
                put_at_corner(still_open);
                place(still_open, true);
                leave_windowless(still_open);
            }
        });
    };

    wf::signal::connection_t<wf::view_unmapped_signal> on_unmapped =
        [=] (wf::view_unmapped_signal *event)
    {
        if (event->view)
        {
            arrivals.erase(event->view->get_id());
#if WF_HAS_XWAYLAND
            x11_pings.erase(event->view->get_id());
#endif
            made_sticky.erase(event->view->get_id());
        }
    };

    wf::signal::connection_t<wf::workspace_changed_signal> on_desktop_changed =
        [=] (wf::workspace_changed_signal *event)
    {
        for (const wf::point_t& shown : {event->old_viewport, event->new_viewport})
        {
            if (shown.x >= windowless_desktops)
            {
                last_desktop[event->output] = shown.x;
            }
        }
    };

    wf::signal::connection_t<wf::output_added_signal> on_output_added =
        [=] (wf::output_added_signal *event)
    {
        event->output->connect(&on_desktop_changed);
    };

    wf::signal::connection_t<wf::output_removed_signal> on_output_removed =
        [=] (wf::output_removed_signal *event)
    {
        last_desktop.erase(event->output);
    };

  public:
    void init() override
    {
        auto& outputs = wf::get_core().output_layout;
        outputs->connect(&on_output_added);
        outputs->connect(&on_output_removed);
        for (wf::output_t *output : outputs->get_outputs())
        {
            output->connect(&on_desktop_changed);
        }

        repo->register_method(HUNG_METHOD, on_hung);
        repo->register_method(ASSIGN_METHOD, on_assign);
        repo->register_method(OPEN_AT_METHOD, on_open_at);
        wf::get_core().connect(&on_mapped);
        wf::get_core().connect(&on_unmapped);
    }

    void fini() override
    {
        on_output_added.disconnect();
        on_output_removed.disconnect();
        on_desktop_changed.disconnect();
        on_mapped.disconnect();
        on_unmapped.disconnect();
        repo->unregister_method(HUNG_METHOD);
        repo->unregister_method(ASSIGN_METHOD);
        repo->unregister_method(OPEN_AT_METHOD);
        arrivals.clear();
#if WF_HAS_XWAYLAND
        x11_pings.clear();
#endif
    }
};
}

DECLARE_WAYFIRE_PLUGIN(program_rules::plugin_t);
