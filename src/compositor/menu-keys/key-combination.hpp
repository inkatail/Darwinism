// A menu entry's shortcut as the shell names it (["Control", "Shift", "S"]),
// and whether a key press is it.

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <xkbcommon/xkbcommon.h>

namespace menu_keys
{
// Bits of our own, so that this needs no compositor.
enum modifier : uint32_t
{
    SHIFT = 1,
    CONTROL = 2,
    ALT = 4,
    SUPER = 8,
};

struct combination_t
{
    uint32_t modifiers = 0;
    xkb_keysym_t key = XKB_KEY_NoSymbol;
};

// Nothing for a list without a key this knows, or without any key.
std::optional<combination_t> read_combination(const std::vector<std::string>& names);

// `plain` is the pressed key's symbol without modifiers, `typed` the one it
// has with those held: Control and "?" is pressed as Control, Shift and "/".
bool is_pressed(const combination_t& wanted, uint32_t held, xkb_keysym_t plain, xkb_keysym_t typed);
} // namespace menu_keys
