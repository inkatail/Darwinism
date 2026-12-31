// The plugin "window-stays-active": the active window keeps looking active
// while it is dragged, and while a menu, the search or the tool that picks a
// part of the screen has the keyboard, as in OS X.
//
// Wayfire keeps such a window activated and draws its title bar so. But Qt
// goes by the keyboard alone (QWaylandDisplay::handleKeyboardFocusChanged) and
// greys the rest of the window, half of a joined title and tool bar with it.
// So the window is told at once that it has the keyboard again. It is told
// only that: the keys still go where Wayfire sends them.

#include <wayfire/core.hpp>
#include <wayfire/nonstd/wlroots-full.hpp>
#include <wayfire/plugin.hpp>
#include <wayfire/seat.hpp>
#include <wayfire/signal-definitions.hpp>
#include <wayfire/toplevel-view.hpp>
#include <wayfire/util.hpp>
#include <wayfire/view-helpers.hpp>
#include <wayfire/view.hpp>

extern "C" {
#include <wlr/types/wlr_xdg_shell.h>
}

namespace window_stays_active
{
class plugin_t : public wf::plugin_interface_t
{
    // The surface that was told it has the keyboard without having it.
    wlr_surface* told = nullptr;
    wf::wl_listener_wrapper on_told_destroyed;

    // Every focus wlroots gives passes the seat's default grab. Ours is the
    // same but for one thing: it first takes back what `told` was told, for no
    // client may hear of a keyboard twice.
    const wlr_keyboard_grab_interface* usual_grab = nullptr;
    wlr_keyboard_grab_interface our_grab{};
    static inline plugin_t* instance = nullptr;

    static wlr_seat* seat() { return wf::get_core().get_current_seat(); }

    template <class Send> static void for_each_keyboard(wlr_surface* surface, Send send)
    {
        wlr_seat_client* client = wlr_seat_client_for_wl_client(seat(), wl_resource_get_client(surface->resource));
        if (!client)
        {
            return;
        }

        const uint32_t serial = wlr_seat_client_next_serial(client);
        wl_resource* keyboard;
        wl_resource_for_each(keyboard, &client->keyboards)
        {
            // wlroots leaves a keyboard that is gone without its data.
            if (wl_resource_get_user_data(keyboard))
            {
                send(keyboard, serial);
            }
        }
    }

    void tell(wlr_surface* surface)
    {
        told = surface;
        on_told_destroyed.set_callback([this](void*) {
            on_told_destroyed.disconnect();
            told = nullptr;
        });
        on_told_destroyed.connect(&surface->events.destroy);

        const wlr_keyboard* device = seat()->keyboard_state.keyboard;
        const wlr_keyboard_modifiers now = device ? device->modifiers : wlr_keyboard_modifiers{};
        for_each_keyboard(surface, [&](wl_resource* keyboard, uint32_t serial) {
            wl_array no_keys;
            wl_array_init(&no_keys);
            wl_keyboard_send_enter(keyboard, serial, surface->resource, &no_keys);
            // It will not hear when a held modifier is let go.
            wl_keyboard_send_modifiers(keyboard, serial, 0, 0, now.locked, now.group);
            wl_array_release(&no_keys);
        });
    }

    void take_back()
    {
        if (!told)
        {
            return;
        }

        wlr_surface* surface = told;
        told = nullptr;
        on_told_destroyed.disconnect();
        for_each_keyboard(surface, [&](wl_resource* keyboard, uint32_t serial) {
            wl_keyboard_send_leave(keyboard, serial, surface->resource);
        });
    }

    // The seat's active view can be the menu that has the keyboard.
    static wayfire_toplevel_view active_window()
    {
        for (wayfire_view view : wf::get_core().get_all_views())
        {
            wayfire_toplevel_view window = wf::toplevel_cast(view);
            if (window && window->activated && window->is_mapped())
            {
                return window;
            }
        }

        return nullptr;
    }

    // Whether the keyboard went to the desktop rather than to another window.
    static bool desktop_has_keyboard(const wf::scene::node_ptr& focus)
    {
        if (!focus)
        {
            return false;
        }

        wayfire_view view = wf::node_to_view(focus);
        if (!view)
        {
            // A grab of Wayfire's own, such as the one that moves a window.
            return true;
        }

        const auto layer = wf::get_view_layer(view);
        return (view->role == wf::VIEW_ROLE_DESKTOP_ENVIRONMENT) && layer && (*layer != wf::scene::layer::BACKGROUND) &&
               (*layer != wf::scene::layer::LOCK);
    }

    wf::signal::connection_t<wf::keyboard_focus_changed_signal> on_focus_changed =
        [this](wf::keyboard_focus_changed_signal* event) {
        wayfire_toplevel_view window = active_window();
        wlr_surface* surface = window ? window->get_wlr_surface() : nullptr;
        // X11 programs hear of the focus from the X server.
        const bool fits =
            surface && wlr_xdg_surface_try_from_wlr_surface(surface) && desktop_has_keyboard(event->new_focus);
        const wlr_surface* focused = seat()->keyboard_state.focused_surface;
        const bool own_client =
            fits && focused && (wl_resource_get_client(focused->resource) == wl_resource_get_client(surface->resource));
        if (!fits || own_client)
        {
            take_back();
        }
        else if (told != surface)
        {
            take_back();
            tell(surface);
            on_activated_changed.disconnect();
            window->connect(&on_activated_changed);
        }
    };

    wf::signal::connection_t<wf::view_activated_state_signal> on_activated_changed =
        [this](wf::view_activated_state_signal* event) {
        if (!event->view->activated)
        {
            take_back();
        }
    };

  public:
    void init() override
    {
        instance = this;
        wlr_seat_keyboard_grab* grab = seat()->keyboard_state.default_grab;
        usual_grab = grab->interface;
        our_grab = *usual_grab;
        our_grab.enter = [](wlr_seat_keyboard_grab* grab, wlr_surface* surface, const uint32_t keycodes[],
                             size_t num_keycodes, const wlr_keyboard_modifiers* modifiers) {
            const bool same_client = instance->told && (wl_resource_get_client(instance->told->resource) ==
                                                           wl_resource_get_client(surface->resource));
            if (same_client)
            {
                instance->take_back();
            }

            instance->usual_grab->enter(grab, surface, keycodes, num_keycodes, modifiers);
        };
        grab->interface = &our_grab;
        wf::get_core().connect(&on_focus_changed);
    }

    void fini() override
    {
        on_focus_changed.disconnect();
        on_activated_changed.disconnect();
        take_back();
        seat()->keyboard_state.default_grab->interface = usual_grab;
        instance = nullptr;
    }
};
} // namespace window_stays_active

DECLARE_WAYFIRE_PLUGIN(window_stays_active::plugin_t);
