// The plugin "menu-keys": tells the shell when a shortcut of the front
// program's menu is pressed, so the menu's title in the panel can light up
// for a moment, as in OS X's menu bar. The program gets the key as always.
//
// IPC method "menu-keys/watch" with "keys", a list of shortcuts such as
// [["Control", "S"], ...]: from then on, the calling program gets the event
// "menu-key" with the shortcut's place in the list as "index" when one is
// pressed in a window or on the desktop. A new list takes the place of the
// one before. Nothing is told of any other key.

#include <map>
#include <string>
#include <vector>

#include <wayfire/core.hpp>
#include <wayfire/nonstd/wlroots-full.hpp>
#include <wayfire/plugin.hpp>
#include <wayfire/plugins/common/shared-core-data.hpp>
#include <wayfire/plugins/ipc/ipc-helpers.hpp>
#include <wayfire/plugins/ipc/ipc-method-repository.hpp>
#include <wayfire/scene.hpp>
#include <wayfire/seat.hpp>
#include <wayfire/signal-definitions.hpp>
#include <wayfire/view-helpers.hpp>
#include <wayfire/view.hpp>

#include "key-combination.hpp"

namespace menu_keys
{
const std::string WATCH_METHOD = "menu-keys/watch";
const std::string EVENT = "menu-key";

static uint32_t held_modifiers(uint32_t held)
{
    return ((held & WLR_MODIFIER_SHIFT) ? SHIFT : 0) | ((held & WLR_MODIFIER_CTRL) ? CONTROL : 0) |
           ((held & WLR_MODIFIER_ALT) ? ALT : 0) | ((held & WLR_MODIFIER_LOGO) ? SUPER : 0);
}

// Whether the menu in the panel belongs to what has the keyboard: a window,
// or the desktop, but not one of the shell's own boxes above them.
static bool is_for_the_menu(wayfire_view view)
{
    const auto layer = view ? wf::get_view_layer(view) : std::nullopt;
    return layer.has_value() && *layer <= wf::scene::layer::WORKSPACE;
}

class plugin_t : public wf::plugin_interface_t
{
    // A shortcut that cannot be read keeps its place, as the index counts.
    using combinations_t = std::vector<std::optional<combination_t>>;

    wf::shared_data::ref_ptr_t<wf::ipc::method_repository_t> repo;
    std::map<wf::ipc::client_interface_t*, combinations_t> watchers;

    wf::ipc::method_callback_full on_watch = [=](const wf::json_t& data, wf::ipc::client_interface_t* client) {
        if (!data.has_member("keys") || !data["keys"].is_array())
        {
            return wf::ipc::json_error("\"keys\" must be a list of shortcuts");
        }
        const wf::json_t keys = data["keys"];
        combinations_t combinations;
        for (size_t at = 0; at < keys.size(); at++)
        {
            std::vector<std::string> names;
            for (size_t name = 0; keys[at].is_array() && name < keys[at].size(); name++)
            {
                if (keys[at][name].is_string())
                {
                    names.push_back(keys[at][name].as_string());
                }
            }
            combinations.push_back(read_combination(names));
        }
        watchers[client] = std::move(combinations);
        return wf::ipc::json_ok();
    };

    wf::signal::connection_t<wf::ipc::client_disconnected_signal> on_client_disconnected =
        [=](wf::ipc::client_disconnected_signal* event) { watchers.erase(event->client); };

    wf::signal::connection_t<wf::input_event_signal<wlr_keyboard_key_event>> on_key =
        [=](wf::input_event_signal<wlr_keyboard_key_event>* signal) {
        if (watchers.empty() || !signal->device || signal->event->state != WL_KEYBOARD_KEY_STATE_PRESSED ||
            !is_for_the_menu(wf::node_to_view(wf::get_core().seat->get_active_node())))
        {
            return;
        }
        wlr_keyboard* keyboard = wlr_keyboard_from_input_device(signal->device);
        if (!keyboard->xkb_state)
        {
            return;
        }
        // xkb counts the kernel's keys from 8.
        const xkb_keycode_t code = signal->event->keycode + 8;
        const xkb_layout_index_t layout = xkb_state_key_get_layout(keyboard->xkb_state, code);
        const xkb_keysym_t* plain = nullptr;
        if (xkb_keymap_key_get_syms_by_level(keyboard->keymap, code, layout, 0, &plain) != 1)
        {
            return;
        }
        const xkb_keysym_t typed = xkb_state_key_get_one_sym(keyboard->xkb_state, code);
        const uint32_t held = held_modifiers(wlr_keyboard_get_modifiers(keyboard));
        for (const auto& [client, combinations] : watchers)
        {
            for (size_t at = 0; at < combinations.size(); at++)
            {
                if (combinations[at] && is_pressed(*combinations[at], held, plain[0], typed))
                {
                    wf::json_t event;
                    event["event"] = EVENT;
                    event["index"] = (int)at;
                    client->send_json(event);
                    break;
                }
            }
        }
    };

  public:
    void init() override
    {
        repo->register_method(WATCH_METHOD, on_watch);
        repo->connect(&on_client_disconnected);
        wf::get_core().connect(&on_key);
    }

    void fini() override
    {
        on_key.disconnect();
        on_client_disconnected.disconnect();
        repo->unregister_method(WATCH_METHOD);
        watchers.clear();
    }
};
} // namespace menu_keys

DECLARE_WAYFIRE_PLUGIN(menu_keys::plugin_t);
