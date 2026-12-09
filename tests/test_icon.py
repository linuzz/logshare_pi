#!/usr/bin/env python3
"""The toolbar icons in data/ follow the NavTools toolbar icon rules.

32x32 with viewBox 0 0 32 32, an opaque plate as the first element, only
filled shapes (what nanosvg in wxWidgets 3.2 and Android draw alike), only
the brand palette, and a glyph that fills about 70 % of the frame.
"""

from __future__ import annotations

import pathlib
import re
import sys
import xml.etree.ElementTree as ET

ROOT = pathlib.Path(__file__).resolve().parents[1]
DATA = ROOT / "data"
SVG_NS = "{http://www.w3.org/2000/svg}"

# state file -> (plate, glyph), as in the NavTools toolbar icons.
STATES = {
    "logshare.svg": ("#282828", "#B4B4B4"),
    "logshare_rollover.svg": ("#282828", "#FFFFFF"),
    "logshare_toggled.svg": ("#898989", "#FFFFFF"),
}
PLATE = {"x": "-1", "y": "-1", "width": "34", "height": "34"}
ALLOWED_TAGS = {"svg", "rect", "path", "circle"}
FORBIDDEN_ATTRS = {"style", "class", "href", "opacity", "fill-opacity"}
# Glyph extent over the 32-unit frame (larger side of the bounding box).
FILL_MIN, FILL_MAX = 0.62, 0.78
MIN_PART = 2.5


def local(name: str) -> str:
    return name.rsplit("}", 1)[-1]


def bbox(elements: list[ET.Element]) -> tuple[float, float, float, float]:
    xs: list[float] = []
    ys: list[float] = []
    for el in elements:
        tag = local(el.tag)
        if tag == "circle":
            cx, cy, r = (float(el.get(k, "0")) for k in ("cx", "cy", "r"))
            xs += [cx - r, cx + r]
            ys += [cy - r, cy + r]
        elif tag == "path":
            d = el.get("d", "")
            if re.search(r"[a-ln-y]", d):
                raise ValueError("path uses relative or curved commands; only absolute M/L/H/V/Z are measured")
            numbers = [float(n) for n in re.findall(r"-?\d+(?:\.\d+)?", d)]
            xs += numbers[0::2]
            ys += numbers[1::2]
    return min(xs), min(ys), max(xs), max(ys)


def problems(name: str, text: str, plate: str, glyph: str) -> list[str]:
    try:
        root = ET.fromstring(text)
    except ET.ParseError as exc:
        return [f"{name}: invalid XML ({exc})"]
    bad = []
    if root.tag != SVG_NS + "svg":
        bad.append(f"{name}: root is not an SVG <svg>")
    if root.get("viewBox") != "0 0 32 32" or root.get("width") != "32" or root.get("height") != "32":
        bad.append(f"{name}: needs width/height 32 and viewBox '0 0 32 32'")
    children = list(root)
    first = children[0] if children else None
    if first is None or local(first.tag) != "rect" or any(first.get(k) != v for k, v in PLATE.items()):
        bad.append(f"{name}: the first element must be the plate {PLATE}")
    elif (first.get("fill") or "").upper() != plate:
        bad.append(f"{name}: plate fill must be {plate}")
    shapes = children[1:]
    if not shapes:
        bad.append(f"{name}: no glyph after the plate")
    for el in root.iter():
        tag = local(el.tag)
        if tag not in ALLOWED_TAGS:
            bad.append(f"{name}: element <{tag}> not allowed")
        if (el.text or "").strip():
            bad.append(f"{name}: text inside <{tag}>")
        for attr, value in el.attrib.items():
            key = local(attr)
            if key.startswith("stroke") or key in FORBIDDEN_ATTRS:
                bad.append(f"{name}: attribute {key} not allowed on <{tag}>")
            if "url(" in value or ("://" in value and key != "xmlns"):
                bad.append(f"{name}: external reference in {key}")
    for el in shapes:
        tag = local(el.tag)
        if (el.get("fill") or "").upper() != glyph:
            bad.append(f"{name}: glyph fill must be {glyph} on <{tag}>")
        if tag == "circle" and 2 * float(el.get("r", "0")) < MIN_PART:
            bad.append(f"{name}: circle thinner than {MIN_PART}")
    if shapes and not bad:
        try:
            x0, y0, x1, y1 = bbox(shapes)
        except ValueError as exc:
            return bad + [f"{name}: {exc}"]
        if x0 < 2 or y0 < 2 or x1 > 30 or y1 > 30:
            bad.append(f"{name}: glyph leaves the 2..30 working area")
        ratio = max(x1 - x0, y1 - y0) / 32
        if not FILL_MIN <= ratio <= FILL_MAX:
            bad.append(f"{name}: glyph fills {ratio:.0%} of the frame, want {FILL_MIN:.0%}-{FILL_MAX:.0%}")
    return bad


def drawing(text: str) -> list[tuple[str, dict[str, str]]]:
    """The glyph geometry without colours, to check the states match."""
    root = ET.fromstring(text)
    return [(local(el.tag), {k: v for k, v in el.attrib.items() if k != "fill"}) for el in list(root)[1:]]


def main() -> int:
    bad = []
    texts = {}
    for name, (plate, glyph) in STATES.items():
        path = DATA / name
        if not path.is_file():
            bad.append(f"data/{name} missing")
            continue
        texts[name] = path.read_text(encoding="utf-8")
        bad += problems(name, texts[name], plate, glyph)
    if len(texts) == len(STATES) and not bad:
        shapes = {name: drawing(text) for name, text in texts.items()}
        if len({repr(s) for s in shapes.values()}) != 1:
            bad.append("the three states must draw the same glyph")
    if bad:
        print("toolbar icons break the rules:", file=sys.stderr)
        print("\n".join(bad), file=sys.stderr)
        return 1

    # The rules must catch the faults they exist for.
    sample = (
        '<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32" viewBox="0 0 32 32">'
        '<rect x="-1" y="-1" width="34" height="34" fill="#282828"/>'
        '<path d="M0 0H8V8Z" stroke="#B4B4B4" fill="#FF0000"/><text fill="#B4B4B4">X</text></svg>'
    )
    found = "\n".join(problems("sample", sample, "#282828", "#B4B4B4"))
    for needle in ("stroke", "glyph fill", "<text>"):
        if needle not in found:
            print(f"the check misses {needle}", file=sys.stderr)
            return 1
    small = (
        '<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32" viewBox="0 0 32 32">'
        '<rect x="-1" y="-1" width="34" height="34" fill="#282828"/>'
        '<circle cx="16" cy="16" r="3" fill="#B4B4B4"/></svg>'
    )
    if "fills" not in "\n".join(problems("small", small, "#282828", "#B4B4B4")):
        print("the check misses a glyph that is too small", file=sys.stderr)
        return 1
    print(f"toolbar icons ok: {len(texts)} SVG in data/")
    return 0


if __name__ == "__main__":
    sys.exit(main())
