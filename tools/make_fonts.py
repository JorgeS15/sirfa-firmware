"""Makes the fonts of the screen, as C files for LVGL.

Use: python tools/make_fonts.py FOLDER_OF_INTER

FOLDER_OF_INTER has Inter-Medium.otf, Inter-SemiBold.otf and Inter-Bold.otf. Needs
Pillow. The result is in the repository, so this is only for changing sizes or
characters. The fonts of LVGL are not used because they have no Portuguese letters.
"""

import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

OUTPUT = Path(__file__).resolve().parent.parent / "ui" / "fonts"
TEXT = [chr(c) for c in range(0x20, 0x7F)] + list("ÀÁÂÃÇÉÊÍÓÔÕÚàáâãçéêíóôõú·º…")
FONTS = [  # name, file, size in pixels, characters
    ("ui_font_16", "Inter-Medium.otf", 16, TEXT),
    ("ui_font_20", "Inter-SemiBold.otf", 20, TEXT),
    ("ui_font_26", "Inter-Bold.otf", 26, TEXT),
    ("ui_font_42", "Inter-Bold.otf", 42, TEXT),
]

# Icons, drawn with lines on a grid of 52 x 52. Same order as UI_ICON_x in widgets.h.
ICON_FIRST = 0xE000
ICON_SIZE = 52
SCALE = 8


def wave(step=1):
    """Response of a tag: three dips, over a line."""
    points = []
    for x in range(7, 46, step):
        dip = max(0.0, 1 - abs(x - 16) / 5) + 0.7 * max(0.0, 1 - abs(x - 27) / 4)
        dip += max(0.0, 1 - abs(x - 37) / 4)
        points.append((x, 12 + 24 * dip))
    return points


ICONS = [
    [("line", wave()), ("line", [(7, 45), (45, 45)])],
    [
        ("line", [(26, 5), (44, 12), (44, 26), (40, 35), (26, 47), (12, 35), (8, 26), (8, 12), (26, 5)]),
        ("line", [(18, 26), (24, 32), (35, 20)]),
    ],
    [
        ("line", [(7, 14), (45, 14)]), ("line", [(7, 26), (45, 26)]), ("line", [(7, 38), (45, 38)]),
        ("dot", (19, 14)), ("dot", (35, 26)), ("dot", (15, 38)),
    ],
    [("ring", (26, 26))]
    + [("line", line) for line in (
        [(26, 6), (26, 14)], [(26, 38), (26, 46)], [(6, 26), (14, 26)], [(38, 26), (46, 26)],
        [(12, 12), (18, 18)], [(34, 34), (40, 40)], [(40, 12), (34, 18)], [(18, 34), (12, 40)])],
]


def text_glyph(font, char, ascent):
    """Returns the advance, the box and the image of a character."""
    advance = font.getlength(char)
    left, top, right, bottom = font.getbbox(char, anchor="ls")
    if right <= left or bottom <= top:
        return advance, 0, 0, None
    image = Image.new("L", (right - left, bottom - top), 0)
    ImageDraw.Draw(image).text((-left, -top), char, font=font, fill=255, anchor="ls")
    return advance, left, -bottom, image


def icon_glyph(shapes):
    image = Image.new("L", (ICON_SIZE * SCALE,) * 2, 0)
    draw = ImageDraw.Draw(image)

    def disc(x, y, radius, fill):
        box = [(v + s * radius) * SCALE for s in (-1, 1) for v in (x, y)]
        draw.ellipse(box, fill=fill)

    for kind, data in shapes:
        if kind == "line":
            draw.line([(x * SCALE, y * SCALE) for x, y in data], fill=255, width=22, joint="curve")
            for x, y in (data[0], data[-1]):
                disc(x, y, 1.37, 255)
        elif kind == "dot":
            disc(*data, 5.5, 255)
            disc(*data, 2.8, 0)
        else:
            disc(*data, 8.4, 255)
            disc(*data, 5.6, 0)
    return ICON_SIZE, 0, 0, image.resize((ICON_SIZE,) * 2, Image.LANCZOS)


def pack(image):
    """Four bits for each pixel, without padding between the lines."""
    levels = [(v * 15 + 127) // 255 for v in image.tobytes()]
    levels += [0] * (len(levels) % 2)
    return [(a << 4) | b for a, b in zip(levels[::2], levels[1::2])]


def ranges(codes):
    """Splits the codes into runs of consecutive ones."""
    runs = []
    for code in codes:
        if runs and code == runs[-1][0] + runs[-1][1]:
            runs[-1][1] += 1
        else:
            runs.append([code, 1])
    return runs


def write(name, codes, glyphs, line_height, base_line, origin):
    bitmap, table = [], ["    {0},"]
    for advance, x, y, image in glyphs:
        width, height = image.size if image else (0, 0)
        table.append(
            f"    {{.bitmap_index = {len(bitmap)}, .adv_w = {round(advance * 16)}, .box_w = {width}, "
            f".box_h = {height}, .ofs_x = {x}, .ofs_y = {y}}},")
        bitmap += pack(image) if image else []
    maps, first = [], 1
    for start, length in ranges(codes):
        maps.append(
            f"    {{.range_start = {start}, .range_length = {length}, .glyph_id_start = {first}, "
            f".type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY}},")
        first += length
    rows = [", ".join(f"0x{b:02X}" for b in bitmap[i:i + 20]) for i in range(0, len(bitmap), 20)]
    source = [
        f"/* Made by tools/make_fonts.py from {origin}. Do not edit. */",
        '#include "lvgl.h"', "",
        "static const uint8_t bitmap[] = {", *(f"    {r}," for r in rows), "};", "",
        "static const lv_font_fmt_txt_glyph_dsc_t glyphs[] = {", *table, "};", "",
        "static const lv_font_fmt_txt_cmap_t maps[] = {", *maps, "};", "",
        "static const lv_font_fmt_txt_dsc_t description = {",
        "    .glyph_bitmap = bitmap,", "    .glyph_dsc = glyphs,", "    .cmaps = maps,",
        f"    .cmap_num = {len(maps)},", "    .bpp = 4,", "};", "",
        f"const lv_font_t {name} = {{",
        "    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,",
        "    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,",
        f"    .line_height = {line_height},", f"    .base_line = {base_line},",
        "    .static_bitmap = 1,", "    .dsc = &description,", "};", ""]
    (OUTPUT / f"{name}.c").write_text("\n".join(source), encoding="utf-8", newline="\n")
    print(f"{name}: {len(glyphs)} glyphs, {len(bitmap)} bytes")


def main():
    folder = Path(sys.argv[1])
    OUTPUT.mkdir(parents=True, exist_ok=True)
    for name, file, size, chars in FONTS:
        font = ImageFont.truetype(str(folder / file), size)
        ascent, descent = font.getmetrics()
        chars = sorted(set(chars))
        glyphs = [text_glyph(font, c, ascent) for c in chars]
        write(name, [ord(c) for c in chars], glyphs, ascent + descent, descent, file)
    codes = [ICON_FIRST + i for i in range(len(ICONS))]
    write("ui_font_icons", codes, [icon_glyph(i) for i in ICONS], ICON_SIZE, 0, "its own drawings")


if __name__ == "__main__":
    main()
