"""The pictures of the keyboard layouts, as the input menu shows them.

OS X keeps its layouts in one file of little-endian 32-bit words: the number
of layouts in the second, and twelve words for each from byte 36. Of those the
first is where the name is, the tenth how long the picture is and the eleventh
where it is, an .icns with 16 points at both densities.
"""

import io
import struct

from PIL import IcnsImagePlugin

HEADER_LENGTH = 36
WORDS_PER_LAYOUT = 12

# The pictures of OS X's layouts by XKB's: "layout" or "layout(variant)". A
# variant that is not here has its layout's.
LAYOUTS = {
    "af": "Afghan Dari",
    "af(ps)": "Afghan Pashto",
    "af(uz)": "Afghan Uzbek",
    "am": "Armenian-HM QWERTY",
    "am(western)": "Armenian-Western QWERTY",
    "ara": "Arabic",
    "ara(azerty)": "Arabic-AZERTY",
    "at": "Austrian",
    "au": "Australian",
    "az": "Azeri",
    "bd": "Bangla",
    "be": "Belgian",
    "bg": "Bulgarian",
    "bg(phonetic)": "Bulgarian - Phonetic",
    "br": "Brazilian",
    "by": "Byelorussian",
    "ca": "Canadian",
    "ca(ike)": "Inuktitut-Nunavut",
    "ca(multix)": "Canadian - CSA",
    "ch": "Swiss German",
    "ch(fr)": "Swiss French",
    "ch(fr_mac)": "Swiss French",
    "ch(fr_nodeadkeys)": "Swiss French",
    "cn(tib)": "Tibetan-Wylie",
    "cn(ug)": "Uyghur",
    "cz": "Czech",
    "cz(qwerty)": "Czech-QWERTY",
    "cz(qwerty-mac)": "Czech-QWERTY",
    "cz(qwerty_bksl)": "Czech-QWERTY",
    "cz(winkeys-qwerty)": "Czech-QWERTY",
    "de": "German",
    "dk": "Danish",
    "ee": "Estonian",
    "es": "Spanish",
    "fi": "Finnish",
    "fi(smi)": "FinnishSami-PC",
    "fo": "Faroese",
    "fr": "French",
    "gb": "British",
    "ge": "Georgian-QWERTY",
    "gr": "Greek",
    "gr(polytonic)": "Greek Polytonic",
    "hr": "Croatian",
    "hu": "Hungarian",
    "hu(qwerty)": "Hungarian-QWERTY",
    "ie": "Irish",
    "il": "Hebrew",
    "il(phonetic)": "Hebrew-QWERTY",
    "in": "Devanagari",
    "in(ben)": "Bangla",
    "in(guj)": "Gujarati",
    "in(guru)": "Gurmukhi",
    "in(kan)": "Kannada",
    "in(mal)": "Malayalam",
    "in(ori)": "Oriya",
    "in(tel)": "Telugu",
    "iq(ku)": "Kurdish-Sorani",
    "ir": "Persian",
    "is": "Icelandic",
    "it": "Italian",
    "kh": "Khmer",
    "kz": "Kazakh",
    "lk": "Sinhala",
    "lt": "Lithuanian",
    "lv": "Latvian",
    "mk": "Macedonian",
    "mm": "Myanmar-QWERTY",
    "mt": "Maltese",
    "nl": "Dutch",
    "no": "Norwegian",
    "no(smi)": "NorwegianSami-PC",
    "np": "Nepali",
    "nz": "Maori",
    "pk": "Urdu",
    "pl": "Polish Pro",
    "pl(qwertz)": "Polish",
    "pt": "Portuguese",
    "ro": "Romanian",
    "ro(std)": "Romanian-Standard",
    "rs": "Serbian",
    "rs(latin)": "Serbian-Latin",
    "ru": "Russian",
    "ru(phonetic)": "Russian - Phonetic",
    "se": "Swedish",
    "se(smi)": "SwedishSami-PC",
    "si": "Slovenian",
    "sk": "Slovak",
    "sk(qwerty)": "Slovak-QWERTY",
    "sk(qwerty_bksl)": "Slovak-QWERTY",
    "th": "Thai",
    "th(pat)": "Thai-PattaChote",
    "tr": "Turkish-QWERTY",
    "tr(f)": "Turkish",
    "ua": "Ukrainian",
    "us": "U.S.",
    "us(chr)": "Cherokee-Nation",
    "us(colemak)": "Colemak",
    "us(dvorak)": "Dvorak",
    "us(dvorak-l)": "Dvorak - Left",
    "us(dvorak-r)": "Dvorak - Right",
    "us(haw)": "Hawaiian",
    "us(intl)": "USInternational-PC",
    "vn": "Vietnamese",
}


def read_pictures(data):
    """{layout's name: its .icns file's bytes}, without those that have none."""
    count = struct.unpack_from("<I", data, 4)[0]
    pictures = {}
    for index in range(count):
        words = struct.unpack_from(f"<{WORDS_PER_LAYOUT}I", data, HEADER_LENGTH + 4 * WORDS_PER_LAYOUT * index)
        name_at, length, picture_at = words[0], words[9], words[10]
        picture = data[picture_at:picture_at + length]
        if picture.startswith(b"icns"):
            pictures[data[name_at:data.index(b"\0", name_at)].decode("utf-8", "replace")] = picture
    return pictures


def readable(icon):
    """The .icns with its small picture under the kind its contents are.

    Most of the layouts call packed colours with a separate mask "icp4", which
    Pillow reads only as PNG; the same contents are usually called "is32".
    """
    at = 8
    while at + 8 <= len(icon):
        kind, length = struct.unpack_from(">4sI", icon, at)
        if kind == b"icp4" and not icon.startswith(b"\x89PNG", at + 8):
            return icon[:at] + b"is32" + icon[at + 4:]
        if length < 8:
            break
        at += length
    return icon


def file_name(layout):
    """"us(dvorak-l)" as a file's name."""
    return layout.replace("(", "-").rstrip(")") + ".png"


def write_pictures(data, folder):
    """Writes each of LAYOUTS at both densities; returns {XKB layout: file name}."""
    folder.mkdir(parents=True, exist_ok=True)
    pictures = read_pictures(data)
    written = {}
    for layout, name in LAYOUTS.items():
        if name not in pictures:
            raise ValueError(f'there is no picture of the layout "{name}"')
        icon = IcnsImagePlugin.IcnsFile(io.BytesIO(readable(pictures[name])))
        target = folder / file_name(layout)
        for density, path in ((1, target), (2, target.with_name(target.stem + "@2x.png"))):
            icon.getimage((16, 16, density)).convert("RGBA").save(path)
        written[layout] = target.name
    return written
