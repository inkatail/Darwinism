#include "key-combination.hpp"

#include <map>

namespace menu_keys
{
namespace
{
const std::map<std::string, uint32_t> MODIFIERS = {
    {"Shift", SHIFT}, {"Control", CONTROL}, {"Alt", ALT}, {"Super", SUPER}};

// Qt's and GTK's names where they are not xkb's.
const std::map<std::string, xkb_keysym_t> KEYS = {
    {"Backspace", XKB_KEY_BackSpace}, {"Del", XKB_KEY_Delete},   {"Enter", XKB_KEY_KP_Enter},
    {"Esc", XKB_KEY_Escape},          {"Ins", XKB_KEY_Insert},   {"PgUp", XKB_KEY_Page_Up},
    {"PgDown", XKB_KEY_Page_Down},    {"Space", XKB_KEY_space},
};

// The one character of `text`, or 0. Shortcuts are UTF-8.
uint32_t only_character(const std::string& text)
{
    if (text.empty())
    {
        return 0;
    }
    const auto first = static_cast<unsigned char>(text[0]);
    const size_t length = first < 0x80 ? 1 : (first >> 5) == 0x6 ? 2 : (first >> 4) == 0xE ? 3 : 4;
    if (text.size() != length)
    {
        return 0;
    }
    uint32_t character = length == 1 ? first : first & (0xFF >> (length + 1));
    for (size_t at = 1; at < length; at++)
    {
        character = (character << 6) | (static_cast<unsigned char>(text[at]) & 0x3F);
    }
    return character;
}

xkb_keysym_t key_named(const std::string& name)
{
    if (const uint32_t character = only_character(name))
    {
        return xkb_keysym_to_lower(xkb_utf32_to_keysym(character));
    }
    if (const auto known = KEYS.find(name); known != KEYS.end())
    {
        return known->second;
    }
    return xkb_keysym_to_lower(xkb_keysym_from_name(name.c_str(), XKB_KEYSYM_CASE_INSENSITIVE));
}
} // namespace

std::optional<combination_t> read_combination(const std::vector<std::string>& names)
{
    combination_t read;
    for (const auto& name : names)
    {
        if (const auto modifier = MODIFIERS.find(name); modifier != MODIFIERS.end())
        {
            read.modifiers |= modifier->second;
        }
        else
        {
            read.key = key_named(name);
        }
    }
    return read.key == XKB_KEY_NoSymbol ? std::nullopt : std::optional(read);
}

bool is_pressed(const combination_t& wanted, uint32_t held, xkb_keysym_t plain, xkb_keysym_t typed)
{
    if (wanted.key == xkb_keysym_to_lower(plain))
    {
        return held == wanted.modifiers;
    }
    return wanted.key == xkb_keysym_to_lower(typed) && (held & ~SHIFT) == (wanted.modifiers & ~SHIFT);
}
} // namespace menu_keys
