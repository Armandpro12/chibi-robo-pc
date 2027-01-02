"""Map of the game code: one rectangle per function, colored by the state of its decompilation.

Used by `decomp_progress.py <game> --progress-map` (writes both files) and by `--check-roadmap` (fails if a tracked file is
not the one the current tables give). Two outputs, drawn from the same rectangles:
  - map_svg   a still picture for the README;
  - map_page  a self-contained web page (no library, no request): details of a function, filters, search,
              zoom with the wheel or two fingers. GitHub Pages serves it from the development branch.

Names, source files, addresses and sizes only: no game data. A name is shown only for a function of decomp/functions.tsv.
No date: the same tables always give the same bytes.
"""
from __future__ import annotations

import json
from html import escape

IMAGE_PATH = "guide/images/decomp-map.svg"
PAGE_PATH = "guide/progress-map/index.html"
SOURCE_URL = "https://github.com/Armandpro12/chibi-robo-pc"
FILES_URL = SOURCE_URL + "/blob/dev/"

# Key, label, color. The order is the one of the legend and the index stored for each function in the page.
STATES = [
    ("verified", "Identical and verified", "#116329"),
    ("identical", "Identical, verification to finish", "#4ac26b"),
    ("rewritten", "Rewritten, not identical", "#d4a72c"),
    ("todo", "Not rewritten yet", "#d8dee4"),
]
WIDTH, LEFT, TOP, MAP_W, MAP_H, GAP, HEAD = 760, 24, 76, 712, 340, 8, 18
MIN_WEIGHT = 4  # bytes: one PowerPC instruction


def state_of(verified: bool, rewritten: bool, identical: bool) -> int:
    """Index in STATES. `verified` and `identical` mean in every version."""
    if identical:
        return 0 if verified else 1
    return 2 if rewritten else 3


def _split(items: list[dict], x: float, y: float, w: float, h: float, out: list) -> None:
    """Cuts the rectangle in two along its longer side, where the two halves of the list weigh closest to the same, and
    so on. The list keeps its order, so functions that follow each other in the program stay close on the map."""
    if len(items) == 1:
        out.append((items[0], x, y, w, h))
        return
    weights = [max(i["size"], MIN_WEIGHT) for i in items]
    total, run, cut, first = sum(weights), 0, 1, weights[0]
    best = None
    for n in range(1, len(items)):
        run += weights[n - 1]
        gap = abs(run - total / 2)
        if best is not None and gap >= best:
            break
        best, cut, first = gap, n, run
    share = first / total
    if w >= h:
        _split(items[:cut], x, y, w * share, h, out)
        _split(items[cut:], x + w * share, y, w * (1 - share), h, out)
    else:
        _split(items[:cut], x, y, w, h * share, out)
        _split(items[cut:], x, y + h * share, w, h * (1 - share), out)


def layout(groups: list[tuple[str, list[dict]]]) -> tuple[list[tuple[str, float, float]], list]:
    """(titles with their position, rectangles) of the groups: the first on the left, the others stacked on the right.
    Every item is {"module", "ref", "size", "state", ...}; an empty group is left out."""
    groups = [(title, sorted(items, key=lambda i: (i["module"], i["ref"]))) for title, items in groups if items]
    sizes = [sum(i["size"] for i in items) for _, items in groups]
    if not groups:
        return [], []
    left = MAP_W if len(groups) == 1 else (MAP_W - GAP) * sizes[0] / sum(sizes)
    boxes = [(LEFT, TOP, left, MAP_H)]
    y, room = TOP, MAP_H - GAP * (len(groups) - 2)
    for size in sizes[1:]:
        h = room * size / sum(sizes[1:])
        boxes.append((LEFT + left + GAP, y, MAP_W - GAP - left, h))
        y += h + GAP
    titles, cells = [], []
    for (title, items), (x, y, w, h) in zip(groups, boxes):
        titles.append((title, x, y))
        _split(items, x, y + HEAD, w, h - HEAD, cells)
    return titles, cells


def totals(groups: list[tuple[str, list[dict]]]) -> list[tuple[int, float]]:
    """(functions, percentage of the code) of every state."""
    items = [i for _, members in groups for i in members]
    size = sum(i["size"] for i in items)
    return [(sum(1 for i in items if i["state"] == s),
             100 * sum(i["size"] for i in items if i["state"] == s) / size if size else 0.0) for s in range(len(STATES))]


def map_svg(groups: list[tuple[str, list[dict]]]) -> str:
    titles, cells = layout(groups)
    tot = totals(groups)
    functions = sum(n for n, _ in tot)
    height = TOP + MAP_H + 70
    summary = "; ".join(f"{label}: {n:,} ({p:.1f} %)" for (_, label, _), (n, p) in zip(STATES, tot))
    paths = [[] for _ in STATES]
    for item, x, y, w, h in cells:
        paths[item["state"]].append(f"M{x:.1f} {y:.1f}h{w:.1f}v{h:.1f}h-{w:.1f}z")
    out = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}" height="{height}" viewBox="0 0 {WIDTH} {height}" '
        f'role="img" aria-label="{escape("Map of the game code. " + summary, quote=True)}" '
        f'font-family="Segoe UI, Helvetica, Arial, sans-serif">',
        f'  <rect x="0.5" y="0.5" width="{WIDTH - 1}" height="{height - 1}" rx="8" fill="#ffffff" stroke="#d0d7de"/>',
        f'  <text x="{LEFT}" y="32" font-size="18" font-weight="600" fill="#1f2328">Map of the game code</text>',
        f'  <text x="{LEFT}" y="52" font-size="12" fill="#59636e">One rectangle per function ({functions:,}), larger when '
        f'the function is longer. Percentages: share of the code.</text>',
    ]
    out += [f'  <text x="{x:.1f}" y="{y + 11:.1f}" font-size="12" font-weight="600" fill="#1f2328">{escape(t)}</text>'
            for t, x, y in titles]
    out += [f'  <path fill="{color}" stroke="#ffffff" stroke-width="0.5" d="{"".join(p)}"/>'
            for (_, _, color), p in zip(STATES, paths) if p]
    for i, ((_, label, color), (n, p)) in enumerate(zip(STATES, tot)):
        x, y = LEFT + i % 2 * 364, TOP + MAP_H + 18 + i // 2 * 24
        out += [f'  <rect x="{x}" y="{y}" width="12" height="12" rx="2" fill="{color}"/>',
                f'  <text x="{x + 18}" y="{y + 10.5}" font-size="12" fill="#1f2328">{escape(label)}: '
                f'<tspan font-weight="600">{n:,}</tspan> ({p:.1f} %)</text>']
    out.append("</svg>")
    return "\n".join(out) + "\n"


def map_page(groups: list[tuple[str, list[dict]]], title: str, source_url: str | None = None,
             files_url: str = "") -> str:
    """Items also have "name" and "file" ("" when the function is not rewritten) and "addresses" ({version: text}).
    `files_url` is put before the file to link it."""
    titles, cells = layout(groups)
    versions = sorted({v for i, *_ in cells for v in i["addresses"]})
    files = sorted({i["file"] for i, *_ in cells if i["file"]})
    data = {
        "files_url": files_url,
        "files": files,
        "versions": versions,
        "titles": [[t, round(x - LEFT, 1), round(y - TOP, 1)] for t, x, y in titles],
        "cells": [[round(x - LEFT, 2), round(y - TOP, 2), round(w, 2), round(h, 2), i["state"], i["size"], i["module"],
                   i["name"], files.index(i["file"]) if i["file"] else -1,
                   *(i["addresses"].get(v, "") for v in versions)] for i, x, y, w, h in cells],
    }
    tot = totals(groups)
    legend = "\n".join(
        f'<label><input type="checkbox" data-state="{n}" checked><i class="s{n}"></i>{escape(label)}: <b>{count:,}</b> '
        f'({p:.1f}&nbsp;%)</label>' for n, ((_, label, _), (count, p)) in enumerate(zip(STATES, tot)))
    link = f'<a href="{escape(source_url, quote=True)}">Source code</a>' if source_url else ""
    values = {
        "TITLE": escape(title), "LEGEND": legend, "LINK": link, "FUNCTIONS": f"{sum(n for n, _ in tot):,}",
        "VIEW": f"0 0 {MAP_W} {MAP_H}",
        "COLORS": "\n".join(f".s{n} {{ fill: {c}; background: {c}; }}" for n, (_, _, c) in enumerate(STATES)),
        "LABELS": json.dumps([label for _, label, _ in STATES]),
        # "</" cannot end the script element early.
        "DATA": json.dumps(data, separators=(",", ":"), ensure_ascii=True).replace("</", "<\\/"),
    }
    page = PAGE
    for key, value in values.items():
        page = page.replace(f"@@{key}@@", value)
    return page


PAGE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>@@TITLE@@: map of the game code</title>
<style>
:root { color-scheme: light dark; --text: #1f2328; --soft: #59636e; --page: #ffffff; --line: #d0d7de; --todo: #d8dee4; }
@media (prefers-color-scheme: dark) {
  :root { --text: #e6edf3; --soft: #9198a1; --page: #0d1117; --line: #3d444d; --todo: #2f363e; }
}
* { box-sizing: border-box; }
body { margin: 0 auto; max-width: 1400px; padding: 20px 16px; background: var(--page); color: var(--text);
  font: 15px/1.45 "Segoe UI", Helvetica, Arial, sans-serif; }
h1 { margin: 0; font-size: 22px; }
p { margin: 4px 0 12px; color: var(--soft); }
a { color: inherit; }
.tools { display: flex; flex-wrap: wrap; gap: 8px 18px; align-items: center; margin-bottom: 12px; }
.tools label { display: inline-flex; align-items: center; gap: 6px; cursor: pointer; }
.tools i { width: 13px; height: 13px; border-radius: 2px; }
input[type=search], button { font: inherit; color: inherit; background: var(--page); border: 1px solid var(--line);
  border-radius: 6px; padding: 5px 10px; }
input[type=search] { width: 260px; max-width: 100%; }
#map { display: block; width: 100%; height: auto; touch-action: pan-y; }
#map rect { stroke: var(--page); stroke-width: .5; vector-effect: non-scaling-stroke; }
#map text { fill: var(--text); font-size: 11px; font-weight: 600; }
#map .off { opacity: .1; }
#map .found, #map rect:hover, #map .picked { stroke: var(--text); stroke-width: 2; }
@@COLORS@@
.s3 { fill: var(--todo); background: var(--todo); }
#info { position: sticky; bottom: 0; min-height: 84px; margin-top: 10px; padding: 8px 12px; background: var(--page);
  border: 1px solid var(--line); border-radius: 8px; overflow-wrap: anywhere; }
#info span { color: var(--soft); }
</style>
</head>
<body>
<h1>@@TITLE@@: map of the game code</h1>
<p>One rectangle per function (@@FUNCTIONS@@), larger when the function is longer. Functions that are neighbors in the
program are neighbors here. Percentages: share of the code. The map also counts code that is written but not running in
the game yet. @@LINK@@</p>
<div class="tools">
@@LEGEND@@
</div>
<div class="tools">
<input id="search" type="search" placeholder="Name, file or address" aria-label="Search a function">
<button id="in" type="button">Zoom in</button>
<button id="out" type="button">Zoom out</button>
<button id="reset" type="button">Reset</button>
<span id="count" role="status"></span>
</div>
<svg id="map" viewBox="@@VIEW@@" role="img" aria-label="Map of the game code"></svg>
<div id="info"></div>
<script>
"use strict";
const LABELS = @@LABELS@@;
const DATA = @@DATA@@;
const NS = "http://www.w3.org/2000/svg", map = document.getElementById("map"), info = document.getElementById("info");
const search = document.getElementById("search"), count = document.getElementById("count");
const FULL = map.getAttribute("viewBox").split(" ").map(Number);
const HINT = "Click or tap a rectangle to see the function. Zoom with the wheel or two fingers, drag to move.";
const fingers = new Map();  // pointers on the map: id -> position
let view = FULL.slice(), picked = null, start = null, moved = false;

const rects = DATA.cells.map((c, n) => {
  const r = document.createElementNS(NS, "rect");
  ["x", "y", "width", "height"].forEach((a, i) => r.setAttribute(a, c[i]));
  r.dataset.n = n;
  r.classList.add("s" + c[4]);
  map.append(r);
  return r;
});
for (const [title, x, y] of DATA.titles) {
  const t = document.createElementNS(NS, "text");
  t.setAttribute("x", x); t.setAttribute("y", y + 11); t.textContent = title;
  map.append(t);
}
const words = DATA.cells.map(c => [c[6], c[7], DATA.files[c[8]] || "", ...c.slice(9)].join(" ").toLowerCase());

function show(n) {
  info.textContent = "";
  if (n === null) { info.textContent = HINT; return; }
  const c = DATA.cells[n], name = document.createElement("b"), more = document.createElement("span");
  name.textContent = c[7] || "Function not rewritten yet";
  const where = DATA.versions.map((v, i) => c[9 + i] ? v + " " + c[9 + i] : "").filter(Boolean).join(", ");
  more.textContent = (c[6] === "dol" ? "Main program" : "Module " + c[6]) + " \\u00b7 " + where + " \\u00b7 "
    + c[5].toLocaleString("en") + " bytes \\u00b7 " + LABELS[c[4]];
  info.append(name, document.createElement("br"), more);
  if (c[8] >= 0) {
    const file = document.createElement("a");
    file.href = DATA.files_url + DATA.files[c[8]];
    file.textContent = DATA.files[c[8]];
    info.append(document.createElement("br"), "File: ", file);
  }
}
function filter() {
  const on = [...document.querySelectorAll("[data-state]")].map(b => b.checked);
  const text = search.value.trim().toLowerCase();
  let found = 0;
  rects.forEach((r, n) => {
    const keep = on[DATA.cells[n][4]] && (!text || words[n].includes(text));
    found += keep;
    r.classList.toggle("off", !keep);
    r.classList.toggle("found", keep && text !== "");
  });
  count.textContent = found.toLocaleString("en") + (found === 1 ? " function" : " functions");
}
const clampWidth = w => Math.min(FULL[2], Math.max(FULL[2] / 40, w));
function setView(x, y, w) {
  w = clampWidth(w);
  const h = w * FULL[3] / FULL[2];
  view = [Math.min(FULL[2] - w, Math.max(0, x)), Math.min(FULL[3] - h, Math.max(0, y)), w, h];
  map.setAttribute("viewBox", view.join(" "));
  map.style.touchAction = w < FULL[2] ? "none" : "";
}
function zoom(factor, px = .5, py = .5) {
  const w = clampWidth(view[2] * factor), h = w * FULL[3] / FULL[2];
  setView(view[0] + (view[2] - w) * px, view[1] + (view[3] - h) * py, w);
}
function pick(n) {
  if (picked !== null) rects[picked].classList.remove("picked");
  picked = n;
  if (n !== null) rects[n].classList.add("picked");
  show(n);
}
const at = e => e.target.dataset && e.target.dataset.n !== undefined ? Number(e.target.dataset.n) : null;

// Where the gesture starts: the middle of the fingers, their distance and the view. Done again when a finger is added or
// lifted, so that the map never jumps.
function grip() {
  const p = [...fingers.values()];
  if (!p.length) { start = null; return; }
  const middle = k => p.reduce((sum, q) => sum + q[k], 0) / p.length;
  start = { x: middle("x"), y: middle("y"), view: view.slice(),
    gap: p.length > 1 ? Math.hypot(p[0].x - p[1].x, p[0].y - p[1].y) : 0 };
}
map.addEventListener("pointerover", e => { if (!fingers.size && at(e) !== null) show(at(e)); });
map.addEventListener("pointerleave", () => show(picked));
map.addEventListener("pointerdown", e => {
  if (!fingers.size) moved = false;
  fingers.set(e.pointerId, { x: e.clientX, y: e.clientY });
  grip();
});
window.addEventListener("pointermove", e => {
  if (!fingers.has(e.pointerId)) return;
  fingers.set(e.pointerId, { x: e.clientX, y: e.clientY });
  const from = start, box = map.getBoundingClientRect();
  grip();
  const to = start;
  start = from;
  if (Math.hypot(to.x - from.x, to.y - from.y) > 4 || Math.abs(to.gap - from.gap) > 4) moved = true;
  if (!moved) return;
  // The point of the map that was under the middle of the fingers stays under it.
  const w = clampWidth(from.gap && to.gap ? from.view[2] * from.gap / to.gap : from.view[2]);
  const scale = from.view[2] / box.width, now = w / box.width;
  setView(from.view[0] + (from.x - box.left) * scale - (to.x - box.left) * now,
    from.view[1] + (from.y - box.top) * scale - (to.y - box.top) * now, w);
});
for (const end of ["pointerup", "pointercancel"])
  window.addEventListener(end, e => { if (fingers.delete(e.pointerId)) grip(); });
// Two fingers zoom the map, not the whole page.
for (const touch of ["touchstart", "touchmove"])
  map.addEventListener(touch, e => { if (e.touches.length > 1 && e.cancelable) e.preventDefault(); }, { passive: false });
map.addEventListener("click", e => { if (!moved) pick(at(e) === picked ? null : at(e)); });
map.addEventListener("wheel", e => {
  if (!e.deltaY || view[2] === FULL[2] && e.deltaY > 0) return;  // whole map shown: the wheel scrolls the page
  e.preventDefault();
  const box = map.getBoundingClientRect();
  zoom(e.deltaY < 0 ? .8 : 1.25, (e.clientX - box.left) / box.width, (e.clientY - box.top) / box.height);
}, { passive: false });
document.getElementById("in").onclick = () => zoom(.6);
document.getElementById("out").onclick = () => zoom(1 / .6);
document.getElementById("reset").onclick = () => {
  search.value = "";
  document.querySelectorAll("[data-state]").forEach(b => { b.checked = true; });
  setView(0, 0, FULL[2]); pick(null); filter();
};
document.querySelectorAll("[data-state]").forEach(b => b.addEventListener("change", filter));
search.addEventListener("input", filter);
show(null); filter();
</script>
</body>
</html>
"""
