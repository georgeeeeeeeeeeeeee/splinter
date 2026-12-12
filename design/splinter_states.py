"""The states sheet (B12): the buffer view in each state, cut from the plug-in's own 2x snapshots, with a line each.

    fault-presets --snapshot build/states/<state>.png --in build/fixtures/drums.wav --state <state> --2x   (checks/states.sh)
    python3 design/splinter_states.py build/states design/states      -> design/states/*.png and design/states.html

Rendered real states, not drawings: Claude's draft for George to look at (wiki/redesign-brief.md section 4.5)."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'third_party', 'lever-design', 'tools'))
from compare import load, save_rgb

STATES = [
    ('busy', 'Macro, busy', 'The readout names the newest tick (each held 250 ms). Stamps: violet Bend, green Break, on the slice each tick hit, fading over about 4 bars. The playing slice is lit up to the head; a jump draws a dashed arc.'),
    ('freeze', 'Freeze', 'The write head stops on the tape strip and its caption says frozen; the window keeps playing what is in the buffer.'),
    ('micro', 'Micro', 'The readout keeps its place, empty and dimmed; no stamps. In the Damage panel the keys read Reverse and Silence, and the lines say what the knobs do.'),
    ('micro-damage', 'Micro: the Damage panel', ''),
    ('armed', 'Break this bar, armed', 'A dashed green mark waits at the right edge until its place before the bar line.'),
    ('playing', 'Break this bar, playing', 'The slice it hits flashes green while the bar breaks.'),
    ('fast', 'Fast ticks', 'Internal clock, Time high: many ticks a second. Each reading still holds 250 ms; only the newest stamp per slice shows.'),
    ('shared', 'Shared stereo', 'Both halves take the same dice, so their stamps line up.'),
]


def crop(src, x, y, w, h, out):
    rgb = []
    load(src, rgb)
    save_rgb(out, [r[2 * x * 3:2 * (x + w) * 3] for r in rgb[2 * y:2 * (y + h)]])


def main(states_dir, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    cells = []
    for key, title, line in STATES:
        if key == 'micro-damage':
            crop(os.path.join(states_dir, 'micro.png'), 864, 74, 364, 316, os.path.join(out_dir, key + '.png'))
            w = 364
        else:
            crop(os.path.join(states_dir, key + '.png'), 52, 74, 796, 316, os.path.join(out_dir, key + '.png'))
            w = 796
        cells.append(f'<figure style="margin:0;width:{w}px"><img src="states/{key}.png" alt="{title}" style="width:{w}px;height:316px;display:block;border-radius:4px">'
                     f'<figcaption><b>{title}</b>{" " + line if line else ""}</figcaption></figure>')
    html = ('<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Splinter states</title><style>'
            "@font-face{font-family:'Barlow';src:url(../third_party/lever-design/assets/fonts/barlow-latin-500-normal.woff2)}"
            "@font-face{font-family:'Barlow';font-weight:600;src:url(../third_party/lever-design/assets/fonts/barlow-latin-600-normal.woff2)}"
            "body{margin:0;background:#121213;color:#b4b8be;font-family:'Barlow';font-size:13px;line-height:18px}"
            '.grid{display:flex;flex-wrap:wrap;gap:28px 24px;padding:24px;width:1616px}'
            'figcaption{margin-top:8px;max-width:796px}b{color:#e4e6ea;font-weight:600;margin-right:6px}'
            'h1{font-weight:600;font-size:15px;color:#e4e6ea;margin:24px 24px 0}'
            '</style></head><body><h1>Splinter: the buffer view\'s states (Claude\'s draft, rendered from the plug-in)</h1>'
            '<div class="grid">' + ''.join(cells) + '</div></body></html>')
    open(os.path.join(os.path.dirname(out_dir.rstrip('/')), 'states.html'), 'w').write(html)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
