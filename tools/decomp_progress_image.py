"""Progress image of the decompilation (SVG), drawn from the numbers of tools/decomp_progress.py.

Used by `decomp_progress.py <game> --progress-image [PATH]` (writes it) and by `--check-roadmap` (fails if the tracked
image is not the one the current numbers give). The README shows it from the development branch, so the page of the
published branch follows the work without being edited.

Plain text SVG, no script, no font file, no date: the same numbers always give the same bytes.
"""
from __future__ import annotations

from html import escape

DEFAULT_PATH = "guide/images/decomp-progress.svg"

WIDTH, LEFT, BAR_W, BAR_H = 760, 24, 712, 14
ROW_TOP, ROW_STEP = 78, 62


def progress_svg(rows: list[dict], functions: int, code_bytes: int, versions: list[str]) -> str:
    """`rows`: {"label", "count", "bytes", "percent_functions", "percent_bytes", "color"}. The bars show the share of
    the functions; the share of the code size is written next to it."""
    height = ROW_TOP + ROW_STEP * len(rows) + 14
    summary = "; ".join(f"{r['label']}: {r['percent_functions']:.2f} % of the functions" for r in rows)
    out = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}" height="{height}" viewBox="0 0 {WIDTH} {height}" '
        f'role="img" aria-label="{escape("Decompilation progress. " + summary, quote=True)}" '
        f'font-family="Segoe UI, Helvetica, Arial, sans-serif">',
        f'  <rect x="0.5" y="0.5" width="{WIDTH - 1}" height="{height - 1}" rx="8" fill="#ffffff" stroke="#d0d7de"/>',
        f'  <text x="{LEFT}" y="32" font-size="18" font-weight="600" fill="#1f2328">Decompilation progress</text>',
        f'  <text x="{LEFT}" y="52" font-size="12" fill="#59636e">{functions:,} functions, {code_bytes:,} bytes of '
        f'code ({escape(" and ".join(sorted(versions)))}). Bars: share of the functions.</text>',
    ]
    for i, r in enumerate(rows):
        y = ROW_TOP + ROW_STEP * i
        filled = round(BAR_W * r["count"] / functions, 1) if functions else 0
        out += [
            f'  <text x="{LEFT}" y="{y + 10}" font-size="14" fill="#1f2328">{escape(r["label"])}</text>',
            f'  <text x="{LEFT + BAR_W}" y="{y + 10}" font-size="13" text-anchor="end" fill="#1f2328">'
            f'<tspan font-weight="600">{r["percent_functions"]:.2f} %</tspan> ({r["count"]:,} functions), '
            f'{r["percent_bytes"]:.2f} % of the code</text>',
            f'  <rect x="{LEFT}" y="{y + 20}" width="{BAR_W}" height="{BAR_H}" rx="4" fill="#eaeef2"/>',
            f'  <rect x="{LEFT}" y="{y + 20}" width="{filled}" height="{BAR_H}" rx="4" fill="{r["color"]}"/>',
        ]
    out.append("</svg>")
    return "\n".join(out) + "\n"
