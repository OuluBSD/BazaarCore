#!/usr/bin/env python3
import json
import re
import sys
from pathlib import Path

root = Path(sys.argv[1])
palette_doc = json.loads((root / "palette.json").read_text())
palette = {
    int(k): tuple(int(v[i:i + 2], 16) for i in (1, 3, 5))
    for k, v in palette_doc["palette"].items()
}
sgr_re = re.compile(rb"\x1b\[([0-9;]*)m")


def parse_ansi(path):
    data = path.read_bytes()
    cells = {}
    x = y = 0
    fg = bg = None
    bold = False
    i = 0
    while i < len(data):
        match = sgr_re.match(data, i)
        if match:
            params = [int(p) if p else 0 for p in match.group(1).split(b";")]
            j = 0
            while j < len(params):
                p = params[j]
                if p == 0:
                    fg = bg = None
                    bold = False
                elif p == 1:
                    bold = True
                elif p == 22:
                    bold = False
                elif p == 39:
                    fg = None
                elif p == 49:
                    bg = None
                elif 30 <= p <= 37:
                    fg = palette[p - 30]
                elif 90 <= p <= 97:
                    fg = palette[p - 90 + 8]
                elif 40 <= p <= 47:
                    bg = palette[p - 40]
                elif 100 <= p <= 107:
                    bg = palette[p - 100 + 8]
                elif p in (38, 48) and j + 2 < len(params) and params[j + 1] == 5:
                    color = palette.get(params[j + 2])
                    if p == 38:
                        fg = color
                    else:
                        bg = color
                    j += 2
                elif p in (38, 48) and j + 4 < len(params) and params[j + 1] == 2:
                    color = tuple(params[j + 2:j + 5])
                    if p == 38:
                        fg = color
                    else:
                        bg = color
                    j += 4
                j += 1
            i = match.end()
            continue
        c = data[i]
        if c == 10:
            y += 1
            x = 0
        elif c == 13:
            x = 0
        elif c >= 32:
            cells[(x, y)] = (chr(c), fg, bg, bold)
            x += 1
        i += 1
    return cells


def rgb(value):
    if value == ".":
        return None
    return tuple(int(value[i:i + 2], 16) for i in (0, 2, 4))


def parse_ctrl(text_path, attrs_path):
    texts = text_path.read_text().splitlines()
    attrs = attrs_path.read_text().splitlines()
    cells = {}
    for y, row in enumerate(texts):
        if y >= len(attrs):
            continue
        tokens = attrs[y].split()
        for x, token in enumerate(tokens):
            char = row[x] if x < len(row) else " "
            colors, _, flags = token.partition(":")
            fg_text, bg_text = colors.split("/")
            cells[(x, y)] = (char, rgb(fg_text), rgb(bg_text), "b" in flags)
    return cells


nc = parse_ansi(root / "ncurses" / "step0.ansi")
cc = parse_ctrl(root / "ctrlcore" / "step0.txt", root / "ctrlcore" / "step0.attrs")
coords = sorted(set(nc) | {point for point, value in cc.items() if value[0] != " "}, key=lambda point: (point[1], point[0]))
text_diffs = []
attr_diffs = []
for point in coords:
    left = nc.get(point)
    right = cc.get(point)
    if left is None or right is None or left[0] != right[0]:
        text_diffs.append((point, None if left is None else left[0], None if right is None else right[0]))
    if left is None or right is None or left[1:] != right[1:]:
        attr_diffs.append((point, left, right))

report = [
    "Ncurses / CtrlCore color and text-attribute comparison",
    "Normalization: SGR ANSI indices resolve through palette.json; SGR default remains null; CtrlCore .attrs RGB and bold map directly.",
    f"Ncurses cells={len(nc)} CtrlCore cells={len(cc)} shared coordinates={len(coords)}",
    f"Text: {len(coords) - len(text_diffs)} matching coordinates, {len(text_diffs)} differing coordinates",
]
for point, left, right in text_diffs:
    report.append(f"  TEXT {point}: ncurses={left!r} ctrlcore={right!r}")
report.append(f"Attributes: {len(coords) - len(attr_diffs)} matching coordinates, {len(attr_diffs)} differing coordinates")
report.append("Per-cell comparison: text plus normalized (fg RGB/default, bg RGB/default, bold)")
for point in coords:
    left = nc.get(point)
    right = cc.get(point)
    text_status = "MATCH" if left is not None and right is not None and left[0] == right[0] else "DIFF"
    attr_status = "MATCH" if left is not None and right is not None and left[1:] == right[1:] else "DIFF"
    report.append(f"  CELL {point}: text={text_status} ncurses={None if left is None else left[0]!r} ctrlcore={None if right is None else right[0]!r}; attrs={attr_status} ncurses={None if left is None else left[1:]} ctrlcore={None if right is None else right[1:]}")
(root / "color-attribute-report.txt").write_text("\n".join(report) + "\n")
print("\n".join(report))
