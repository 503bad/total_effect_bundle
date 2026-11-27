"""Build the dock's icon font (data/icons/teb-icons.ttf) and the id -> codepoint
table (src/dock/teb-icons.inc) from Google's Material Symbols Rounded.

Every card icon is one glyph of this font, so all icons share one style:
monochrome, Rounded, weight 400, unfilled. To change an icon, edit ICONS below
(names: https://fonts.google.com/icons) and run:

    npm pack material-symbols@0.49.0 && tar xzf material-symbols-0.49.0.tgz
    python tools/make_icons.py package/material-symbols-rounded.woff2

Needs fontTools + brotli (pip install fonttools brotli).
Material Symbols is Apache-2.0 (see THIRD-PARTY-NOTICES.txt).
"""
import os
import sys

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

# kind -> {card id: icon name}; "*" is the fallback for ids not listed.
ICONS = {
    "font": {
        "*": "text_fields", "none": "text_fields", "flame": "local_fire_department",
        "rainbow": "looks", "neon": "lightbulb", "bloom": "flare", "water": "water_drop",
        "glitch": "blur_linear", "watersurface": "waves", "spotlight": "highlight",
        "chroma": "palette", "godray": "wb_sunny", "scanline": "view_headline", "arc": "bolt",
        "circuit": "memory", "sparkle": "auto_awesome", "dust": "grain", "imagedeco": "filter_vintage",
        "depth3d": "view_in_ar", "cube": "deployed_code", "sidebound": "keyboard_tab",
        "hop": "airline_stops", "counter": "_123", "slice": "content_cut", "slidein": "swap_vert",
        "jitter": "earthquake", "slime": "bubble_chart", "wave": "show_chart", "flip": "flip",
        "storyteller": "auto_stories", "fontswitch": "font_download", "roll": "_360",
        "outliner": "border_color", "puzzle": "extension", "cartoon": "draw",
    },
    "screen": {
        "*": "filter", "sfx_sepia": "tonality", "sfx_cartoon": "brush", "sfx_pixel_art": "grid_on",
        "sfx_insta_grade": "photo_filter", "sfx_old_film": "movie", "sfx_vhs": "live_tv",
        "sfx_bloom": "flare", "sfx_focus": "center_focus_strong", "sfx_crunch": "contrast",
        "sfx_glitch": "blur_linear", "sfx_rain": "rainy", "set_rim_light": "wb_iridescent",
        "set_glow": "light_mode", "set_inner_glow": "brightness_7", "set_echo": "animation",
    },
    "background": {
        "*": "auto_awesome", "smoke": "cloud", "embers": "fireplace", "snow": "ac_unit",
        "clouds": "filter_drama", "sparkles": "auto_awesome", "bubble": "bubble_chart",
        "gravity": "south", "voice": "graphic_eq", "magiccircle": "magic_button",
        "radial": "sunny", "imgparticle": "photo_library", "dotlight": "blur_on",
        "beatspot": "highlight", "textparticle": "format_shapes", "flame": "local_fire_department",
    },
    "transition": {
        "*": "swap_horiz",
        "teb_tr_iris": "camera", "teb_tr_aperture": "fit_screen", "teb_tr_slice": "view_column",
        "teb_tr_bands": "table_rows", "teb_tr_grid": "grid_on", "teb_tr_droste": "picture_in_picture_alt",
        "teb_tr_stack": "stacks", "teb_tr_rule": "horizontal_rule", 
        "teb_tr_calibre": "adjust", "teb_tr_film": "movie",
        "teb_tr_knockout": "title", "teb_tr_count": "counter_4",
        "teb_tr_beatsplit": "vertical_split", "teb_tr_reframe": "crop", "teb_tr_marquee": "view_carousel",
        "teb_tr_quad": "window", "teb_tr_deck": "style", "teb_tr_blinds": "blinds",
        "teb_tr_misreg": "join", "teb_tr_scope": "monitor_heart", "teb_tr_sequencer": "apps",
        "teb_tr_barwipe": "swipe_right", "teb_tr_zoomcut": "zoom_in", "teb_tr_aspect": "aspect_ratio",
        "teb_tr_onebit": "looks_one", "teb_tr_scanband": "density_medium",
        "teb_tr_th_clock": "schedule", "teb_tr_th_gothic": "church", "teb_tr_th_swing": "swap_calls",
        "teb_tr_th_steampunk": "settings", "teb_tr_th_heavy": "swords", "teb_tr_th_hardrock": "bolt",
        "teb_tr_th_rugged": "landscape", "teb_tr_th_news": "newspaper", "teb_tr_th_cyber": "memory",
        "teb_tr_th_metal": "hardware",
        "teb_tr_fl_shape": "category", "teb_tr_fl_paper": "sticky_note_2", "teb_tr_fl_dots": "blur_on",
        "teb_tr_fl_orbit": "orbit", "teb_tr_fl_columns": "bar_chart", "teb_tr_fl_window": "web_asset",
        "teb_tr_fl_puzzle": "extension", "teb_tr_fl_rain": "south", "teb_tr_fl_tilt": "texture",
        "teb_tr_tl_truchet": "pattern", "teb_tr_tl_construct": "hexagon", "teb_tr_tl_split": "splitscreen",
        "teb_tr_tl_checker": "view_module", "teb_tr_tl_saw": "ssid_chart", "teb_tr_tl_tess": "change_history",
        "teb_tr_tl_ticker": "keyboard_double_arrow_right", "teb_tr_tl_iso": "deployed_code",
        "teb_tr_tl_halves": "contrast", "teb_tr_tl_mirror": "flip", "teb_tr_tl_composer": "interests",
    },
    "part": {
        "*": "widgets", "background": "wallpaper", "frame": "crop_free", "screen": "desktop_windows",
        "camera": "videocam", "title": "title", "channel": "person", "clock": "schedule",
        "ticker": "swap_horiz", "badge": "radio_button_checked", "chat": "chat",
        "transcript": "closed_caption", "hud": "speed", "hudmini": "donut_small", "fx": "celebration",
        "weather": "ac_unit", "alert": "star", "label": "text_fields", "image": "image",
        "scene": "pause_circle",
    },
    "layout": {"*": "crop_landscape", "part": "widgets", "portrait": "crop_portrait"},
}

FAMILY = "TEB Icons"


def main(src):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    font = TTFont(src)
    rev = {}
    for cp, g in font.getBestCmap().items():
        if cp >= 0xE000:
            rev.setdefault(g, cp)
    missing = sorted({n for m in ICONS.values() for n in m.values() if n not in rev})
    if missing:
        sys.exit("unknown icon names: " + ", ".join(missing))

    font = instancer.instantiateVariableFont(font, {"FILL": 0, "GRAD": 0, "opsz": 48, "wght": 400})
    opts = subset.Options()
    opts.layout_features = []
    opts.notdef_outline = True
    opts.name_IDs = ["*"]
    sub = subset.Subsetter(opts)
    sub.populate(unicodes=sorted({rev[n] for m in ICONS.values() for n in m.values()}))
    sub.subset(font)
    for rec in font["name"].names:
        if rec.nameID in (1, 4, 16):
            rec.string = FAMILY
        elif rec.nameID == 6:
            rec.string = FAMILY.replace(" ", "")
    font.flavor = None
    out = os.path.join(root, "data", "icons", "teb-icons.ttf")
    font.save(out)

    lines = ["// Generated by tools/make_icons.py - do not edit by hand.",
             "// {kind, card id, Material Symbols codepoint}  // icon name"]
    for kind, m in ICONS.items():
        for cid, name in m.items():
            lines.append('{"%s", "%s", 0x%04X}, // %s' % (kind, cid, rev[name], name))
    with open(os.path.join(root, "src", "dock", "teb-icons.inc"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("icons:", len({n for m in ICONS.values() for n in m.values()}), "bytes:", os.path.getsize(out))


if __name__ == "__main__":
    main(sys.argv[1])
