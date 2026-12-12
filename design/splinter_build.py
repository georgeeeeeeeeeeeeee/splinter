"""Splinter in Graphite: generates target.html (the main window) from George's design (Splinter_Graphite_redesign.pdf,
12 Dec 2026). The PDF is a flat 3x picture, so every position here was measured from it (wiki/redesign-brief.md
section 4) and checked by rendering this page and comparing it region by region (lever-design/tools/compare.py).
Coordinates are px at 100 %, inside the plate (the plate sits at 28, 10 in the 1280 x 820 window).

    python3 splinter_build.py local.json target.html [--v0]

--v0 draws the knob angles as George's picture shows them (for the match against it); without it the pointers come
from the real parameter ranges (brief section 4.3). Helpers ported from Scatter's scatter_build.py (the same family)."""
import math, random, json, sys

OCHRE = '#d39a3f'
BEND, BREAK, CORRUPT = '#9d8fe0', '#84c7a8', '#e4e6ea'      # data colours (B15)
TXT, LBL, CAPC, DIM, MUTED = '#e4e6ea', '#b4b8be', '#8e939a', '#7d828a', '#a3a6ab'
ENG = 'text-shadow:0 -1px 0 rgba(0,0,0,.75),0 1px 0 rgba(255,255,255,.06)'
CAP = f"position:absolute;font-family:'Barlow Condensed';font-weight:600;font-size:10.5px;letter-spacing:.16em;text-transform:uppercase;color:{CAPC};{ENG}"
LAB = f"position:absolute;font-family:'Barlow';font-weight:500;font-size:13px;color:{LBL};{ENG}"
VAL = f"position:absolute;font-family:'Plex';font-weight:400;font-size:12.5px;color:{TXT}"
V0 = '--v0' in sys.argv


def helmet(A):
    ff = ''.join(f"@font-face{{font-family:'{f}';font-weight:{w};src:url({A[k]}) format('woff2')}}"
                 for f, w, k in (('Barlow', 500, 'b500'), ('Barlow', 600, 'b600'), ('Barlow Condensed', 500, 'c500'),
                                 ('Barlow Condensed', 600, 'c600'), ('Plex', 400, 'p400'), ('Plex', 500, 'p500')))
    return f"""<style>
{ff}
body{{margin:0;background:#121213}}
.gplate{{background-image:url({A['plate']});background-size:1224px 800px}}
button{{font:inherit;cursor:pointer;padding:0}}
</style>"""


KN = {72: (100, 'k72'), 56: (78, 'k56'), 44: (61, 'k44'), 36: (50, 'k36')}


def knob(A, size, cx, cy, angle, ptr='#d9dadc'):
    img, key_ = KN[size]
    face = size * 0.80
    s = f'<img src="{A[key_]}" alt="" style="position:absolute;left:{cx-img/2}px;top:{cy-img/2}px;width:{img}px;height:{img}px">'
    L, top, w = face * 0.30, face * 0.08, 2.5 if size >= 44 else 2
    s += (f'<div aria-hidden="true" style="position:absolute;left:{cx-face/2}px;top:{cy-face/2}px;width:{face}px;height:{face}px;transform:rotate({angle:.1f}deg)">'
          f'<div style="position:absolute;left:{face/2-w/2}px;top:{top:.1f}px;width:{w}px;height:{L:.1f}px;border-radius:1.5px;background:{ptr};box-shadow:0 0 2px rgba(0,0,0,.6)"></div></div>')
    return s


def ang(t): return -135 + 270 * t


# Where a value sits on its knob, as the plug-in maps it: ((v - lo) / (hi - lo)) ** skew (juce::NormalisableRange).
def at(v, lo, hi, skew=1.0): return ((v - lo) / (hi - lo)) ** skew


def pick(real, v0):
    """The knob position: the real one, or (with --v0) the angle George's picture shows, as a 0..1 position."""
    return v0 if V0 else real


def lampdot(cx, cy, on):
    if on:
        return (f'<div aria-hidden="true" style="position:absolute;left:{cx-3}px;top:{cy-3}px;width:6px;height:6px;border-radius:50%;'
                f'background:{OCHRE};box-shadow:0 0 6px rgba(211,154,63,.8)"></div>')
    return (f'<div aria-hidden="true" style="position:absolute;left:{cx-3}px;top:{cy-3}px;width:6px;height:6px;border-radius:50%;'
            'background:#141517;box-shadow:inset 0 0 0 1px rgba(255,255,255,.08)"></div>')


def key(x, y, w, h, text, on=False, size=12.5, colour=None, dim=False, aria=None, lamp=None, align='center', pad=0):
    col = colour or (OCHRE if on else ('#6f747b' if dim else '#c9ccd1'))
    if on:
        bg = 'background:linear-gradient(180deg,#151618,#1d1e21);box-shadow:inset 0 1px 3px rgba(0,0,0,.85),0 1px 0 rgba(255,255,255,.07)'
    else:
        bg = 'background:linear-gradient(180deg,#3d3e43,#2c2d31);box-shadow:0 1px 2px rgba(0,0,0,.6),inset 0 1px 0 rgba(255,255,255,.13),inset 0 0 0 1px rgba(0,0,0,.35)'
    al = f' aria-label="{aria}"' if aria else ''
    s = (f"<button{al} style=\"position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px;border:0;border-radius:3px;{bg};"
         f"font-family:'Barlow';font-weight:500;font-size:{size}px;color:{col};text-align:{align};padding-left:{pad}px\">{text}</button>")
    if lamp is not None:
        s += lampdot(x + lamp[0], y + h / 2, lamp[1])
    return s


def seg(x, y, items, sel, w, h=26, font="'Barlow'", size=12.5, colours=None):
    total = len(items) * w + (len(items) - 1) * 2 + 4
    s = (f'<div style="position:absolute;left:{x}px;top:{y}px;width:{total}px;height:{h}px;box-sizing:border-box;padding:2px;display:flex;gap:2px;'
         'border-radius:4px;background:#141517;box-shadow:inset 0 1px 3px rgba(0,0,0,.8),0 1px 0 rgba(255,255,255,.07)">')
    for i, it in enumerate(items):
        c = (colours[i] if colours else None)
        if i == sel:
            s += (f"<button style=\"width:{w}px;border:0;border-radius:2px;background:linear-gradient(180deg,#45464b,#34353a);box-shadow:0 1px 2px rgba(0,0,0,.6),inset 0 1px 0 rgba(255,255,255,.14);"
                  f"font-family:{font};font-weight:500;font-size:{size}px;color:{c or TXT}\">{it}</button>")
        else:
            s += f"<button style=\"width:{w}px;border:0;border-radius:2px;background:transparent;font-family:{font};font-weight:500;font-size:{size}px;color:{c or DIM}\">{it}</button>"
    return s + '</div>'


def display(x, y, w, h, inner, colour=TXT, font="'Plex'", size=13, pad=11, menu=False):
    s = (f"<div style=\"position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px;box-sizing:border-box;border-radius:3px;"
         f"background:linear-gradient(180deg,#0f1012,#16171a);box-shadow:inset 0 2px 4px rgba(0,0,0,.9),0 1px 0 rgba(255,255,255,.07);"
         f"color:{colour};font-family:{font};font-size:{size}px;line-height:{h}px;padding-left:{pad}px;white-space:nowrap\">{inner}")
    if menu:
        s += (f'<svg aria-hidden="true" viewBox="0 0 10 6" style="position:absolute;right:11px;top:{h/2-3}px;width:9px;height:6px">'
              '<path d="M1 1 L5 5 L9 1" fill="none" stroke="#7c7f85" stroke-width="1.4"></path></svg>')
    return s + '</div>'


def well(x, y, w, h, inner='', extra=''):
    return (f'<div style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px;border-radius:4px;background:linear-gradient(180deg,#131416,#0d0e10);'
            f'box-shadow:inset 0 3px 10px rgba(0,0,0,.9),inset 0 0 0 1px rgba(0,0,0,.7),0 1px 0 rgba(255,255,255,.07);overflow:hidden;{extra}">{inner}</div>')


def seamv(x, y, h):
    return f'<div aria-hidden="true" style="position:absolute;left:{x}px;top:{y}px;width:1px;height:{h}px;background:#151618;box-shadow:1px 0 0 rgba(255,255,255,.07)"></div>'


def seamh(x, y, w):
    return f'<div aria-hidden="true" style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:1px;background:#151618;box-shadow:0 1px 0 rgba(255,255,255,.07)"></div>'


def logo(x, y, w):
    h = w * 176 / 210
    return (f'<svg role="img" aria-label="Lever Studios" viewBox="0 0 210 176" style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h:.1f}px;'
            'filter:drop-shadow(0 -1px 0 rgba(0,0,0,.8)) drop-shadow(0 1px 0 rgba(255,255,255,.07))">'
            '<path fill="#9a9ea5" d="M5 0 H205 A5 5 0 0 1 210 5 V171 A5 5 0 0 1 205 176 H5 A5 5 0 0 1 0 171 V5 A5 5 0 0 1 5 0 Z M19 19 V157 H191 V19 Z M51.5 15 H70.5 V111.5 H170 V161 H151 V130.5 H51.5 Z"></path></svg>')


def wordmark(x, y):
    """SPLINTER, broken (George's picture): the word in three horizontal bands cut apart by thin gaps, the middle band
    shifted sideways. Barlow 600, widely spaced like Scatter's name. Bands in px from the top of the box."""
    st = (f"position:absolute;left:0;top:0;font-family:'Barlow';font-weight:600;font-size:{WM_SIZE}px;letter-spacing:{WM_TRACK}em;"
          f"line-height:{WM_LH}px;color:#cfd2d6;white-space:nowrap;{ENG}")
    (a0, a1), (b0, b1), c0 = WM_BANDS
    band = lambda t, b_, dx: (f'<div aria-hidden="true" style="{st};left:{dx}px;clip-path:polygon(0 {t}px,100% {t}px,100% {b_}px,0 {b_}px)">SPLINTER</div>')
    return (f'<div role="img" aria-label="Splinter" style="position:absolute;left:{x}px;top:{y}px;width:170px;height:{WM_LH}px">'
            + band(a0, a1, 0) + band(b0, b1, WM_SHIFT) + band(c0, WM_LH, 0) + '</div>')


WM_SIZE, WM_TRACK, WM_LH, WM_SHIFT = 20, 0.417, 24, 3
WM_BANDS = ((0, 10.5), (11.5, 14.2), 15.2)


def ctl(A, size, cx, cy, t, label, value, ptr='#d9dadc'):
    """A knob with its name and value under it (positions measured: name centre cy + 44.5 / + 35, value 16 below)."""
    s = knob(A, size, cx, cy, ang(t), ptr)
    ly = cy + (44.5 if size >= 56 else 39 if size == 44 else 35)
    s += f'<div style="{LAB};left:{cx-60}px;top:{ly-9}px;width:120px;height:18px;line-height:18px;text-align:center">{label}</div>'
    s += f'<div style="{VAL};left:{cx-60}px;top:{ly+7}px;width:120px;height:18px;line-height:18px;text-align:center">{value}</div>'
    return s


def cap(x, cy, text, size=10.5, colour=None):
    c = f';color:{colour}' if colour else ''
    return f'<div style="{CAP};left:{x}px;top:{cy-8.5}px;height:16px;line-height:16px;font-size:{size}px{c}">{text}</div>'


# ---- the buffer well (the buffer view, B1-B9), well-relative px -------------------------------------------------
def wave(x0, x1, cy, amp, seed, n=190):
    rnd = random.Random(seed)
    up, dn = [], []
    for i in range(n + 1):
        t = i / n
        env = 0.55 + 0.35 * math.sin(t * 9.0 + seed) * math.sin(t * 2.3 + seed * 0.7)
        a = amp * max(0.18, min(1.0, env + rnd.uniform(-0.18, 0.22)))
        b = amp * max(0.18, min(1.0, env + rnd.uniform(-0.18, 0.22)))
        X = x0 + (x1 - x0) * t
        up.append(f'{X:.1f},{cy-a:.1f}'); dn.append(f'{X:.1f},{cy+b:.1f}')
    return ' '.join(up + dn[::-1])


def bufferwell():
    W, H = 796, 316
    P = [cap(16, 20.5, 'Buffer · 1/4 · 8 slices · unique dice')]
    # the readout and its tick lamp (B2)
    P.append(f"<div style=\"position:absolute;right:{W-750}px;top:10px;height:18px;line-height:18px;font-family:'Plex';font-size:13px;letter-spacing:.02em;color:{TXT}\">REVERSE · 2 OCT · JUMP 4/8</div>")
    P.append(lampdot(775, 18, True))
    # tape strip (B5): the whole 65 s, the window bracket, the write head
    tx, ty, tw, th = 16, 38, 764, 14
    P.append(f'<div style="position:absolute;left:{tx}px;top:{ty}px;width:{tw}px;height:{th}px;border-radius:3px;background:#17181b"></div>')
    P.append(f'<svg aria-hidden="true" width="{W}" height="{H}" style="position:absolute;left:0;top:0">'
             f'<polygon points="{wave(tx, 742, ty + th / 2, 5.5, 11, 260)}" fill="#5a5d62" opacity=".9"></polygon></svg>')
    P.append(f'<div style="position:absolute;left:582px;top:{ty}px;width:130px;height:{th}px;box-sizing:border-box;border:1px solid #8e939a;border-radius:3px"></div>')
    P.append(f'<div style="position:absolute;left:742px;top:{ty}px;width:2px;height:{th}px;background:{OCHRE}"></div>')
    P.append(cap(16, 63, '65 s tape · write head', size=9.5))
    # the window: 8 slices, L above R
    x0, x1 = 16, 780
    sw = (x1 - x0) / 8
    halves = ((74, 186, 'L', 7), (191, 304, 'R', 23))
    stamps = {('L', 1): (BEND, .22, 'arc'), ('L', 3): (BREAK, .55, 'bars'), ('L', 4): (BREAK, .16, 'bars'), ('L', 6): (BEND, .42, 'arc'),
              ('R', 0): (BREAK, .40, 'bars'), ('R', 3): (BEND, .55, 'arc'), ('R', 5): (BREAK, .38, 'bars'), ('R', 7): (BEND, .14, 'arc')}
    svg = [f'<svg aria-hidden="true" width="{W}" height="{H}" style="position:absolute;left:0;top:0">',
           '<defs><pattern id="hatch" width="6" height="6" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
           '<line x1="0" y1="0" x2="0" y2="6" stroke="#e4e6ea" stroke-opacity=".28" stroke-width="2"></line></pattern></defs>']
    for top, bot, name, seed in halves:
        for i in range(8):
            st = stamps.get((name, i))
            if st:
                svg.append(f'<rect x="{x0+i*sw:.1f}" y="{top}" width="{sw:.1f}" height="{bot-top}" fill="{st[0]}" opacity="{st[1]*0.55:.2f}"></rect>')
        svg.append(f'<polygon points="{wave(x0, x1, (top + bot) / 2, (bot - top) * 0.43, seed)}" fill="#b9bcc1" opacity=".86"></polygon>')
        for i in range(1, 8):
            svg.append(f'<line x1="{x0+i*sw:.1f}" y1="{top}" x2="{x0+i*sw:.1f}" y2="{bot}" stroke="#2a2c30" stroke-width="1"></line>')
        for i in range(8):
            st = stamps.get((name, i))
            if not st:
                continue
            sx, c = x0 + i * sw + 8, st[0]
            op = min(1, st[1] * 1.6)
            if st[2] == 'arc':
                svg.append(f'<path d="M{sx:.1f} {top+18} Q{sx+6:.1f} {top+6} {sx+12:.1f} {top+18}" fill="none" stroke="{c}" stroke-width="1.6" opacity="{op:.2f}"></path>')
            else:
                for k in range(3):
                    svg.append(f'<line x1="{sx+k*5:.1f}" y1="{top+8}" x2="{sx+k*5:.1f}" y2="{top+20}" stroke="{c}" stroke-width="1.6" opacity="{op:.2f}"></line>')
        svg.append(f'<rect x="{x0+3*sw+46:.1f}" y="{top}" width="{sw-46:.1f}" height="{bot-top}" fill="url(#hatch)"></rect>')
    svg.append(f'<line x1="{x0}" y1="188.5" x2="{x1}" y2="188.5" stroke="#26282c" stroke-width="1"></line>')
    # the lit slice: the playhead and its speed trail
    svg.append(f'<rect x="{x0+3*sw:.1f}" y="74" width="{349.5-x0-3*sw:.1f}" height="230" fill="#e4e6ea" opacity=".10"></rect>')
    svg.append('<line x1="350" y1="76" x2="350" y2="304" stroke="#f1f2f4" stroke-width="2"></line>')
    svg.append('<path d="M344 82 L352 77 L352 87 Z" fill="#f1f2f4"></path>')
    # the jump arc: from the old head to the new one, dashed, clipped to the well's wave area
    svg.append('<clipPath id="wa"><rect x="16" y="74" width="764" height="230"></rect></clipPath>')
    svg.append(f'<path d="M658 88 Q505 50 358 80" fill="none" stroke="{BREAK}" stroke-width="1.6" stroke-dasharray="5 4" opacity=".9" clip-path="url(#wa)"></path>')
    svg.append(f'<path d="M352 82 L361 77 L361 87 Z" fill="{BREAK}"></path>')
    # Break this bar waiting at the right edge (B9)
    svg.append(f'<rect x="766.5" y="76.5" width="11" height="225" rx="3" fill="none" stroke="{BREAK}" stroke-width="1" stroke-dasharray="4 3" opacity=".8"></rect>')
    svg.append('</svg>')
    P.append(''.join(svg))
    P.append(f"<div style=\"position:absolute;left:22px;top:77px;font-family:'Plex';font-size:10px;color:{DIM}\">L</div>")
    P.append(f"<div style=\"position:absolute;left:22px;top:194px;font-family:'Plex';font-size:10px;color:{DIM}\">R</div>")
    return well(24, 64, W, H, ''.join(P))


def damage(A):
    x, y, w, h = 836, 64, 364, 316
    P = [f'<div style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px;border-radius:4px;'
         'box-shadow:inset 0 0 0 1px rgba(0,0,0,.55),inset 0 1px 0 rgba(255,255,255,.05),0 1px 0 rgba(255,255,255,.06);background:rgba(0,0,0,.10)"></div>']
    P.append(cap(x + 16, y + 20.5, 'Damage'))
    rows = (('Bend', '62%', BEND, pick(0.62, 0.62), 'Tape stop zone: reverse, octaves, slew, stops', True),
            ('Break', '48%', BREAK, pick(0.48, 0.48), 'Subdivide zone: halve, jump, subdivide', True),
            ('Corrupt', '35%', CORRUPT, pick(0.35, 0.35), 'Decimate · step 5 of 12. At 0 it is off.', False))
    for i, (name, val, col, t, line, onkey) in enumerate(rows):
        ky = y + 70 + i * 74
        P.append(knob(A, 56, x + 44, ky, ang(t)))
        P.append(f'<div aria-hidden="true" style="position:absolute;left:{x+89.5}px;top:{ky-24}px;width:7px;height:7px;border-radius:50%;background:{col}"></div>')
        P.append(f"<div style=\"position:absolute;left:{x+104}px;top:{ky-30}px;height:20px;line-height:20px;font-family:'Barlow';font-weight:500;font-size:14px;color:{TXT}\">{name}"
                 f"<span style=\"font-size:12.5px;color:#c9ccd1;margin-left:8px\">{val}</span></div>")
        P.append(f"<div style=\"position:absolute;left:{x+90}px;top:{ky-6}px;width:176px;font-family:'Barlow';font-weight:500;font-size:12.5px;line-height:16px;color:#9a9ea5\">{line}</div>")
        if onkey:
            P.append(key(x + 284, ky - 28, 64, 26, '<span style="margin-left:12px">On</span>', lamp=(21, True)))
    P.append(cap(x + 90, y + 258.5, 'Corrupt type', size=9.5))
    for i, t in enumerate(('Decim.', 'Dropout', 'Destroy', 'DJ filt.', 'Vinyl')):
        P.append(key(x + 90 + round(i * 52.4, 1), y + 268, 50, 29, t, on=(i == 0), size=12))
    return ''.join(P)


def body(A):
    P = []
    # header
    P.append(wordmark(22, 17))
    P.append(cap(204, 33.5, 'Preset'))
    P.append(display(256, 18, 170, 28, 'Short circuit', colour=OCHRE, size=12.5, menu=True))
    P.append(cap(450, 33.5, 'Mode'))
    P.append(seg(494, 18, ['Macro', 'Micro'], 0, 64, h=28, size=12.5))
    P.append(cap(654, 33.5, 'Clock'))
    P.append(seg(700, 18, ['Internal', 'Host', 'Note'], 1, 54, h=28, size=12.5))
    P.append(f"<div style=\"position:absolute;left:878px;top:23px;height:18px;line-height:18px;font-family:'Plex';font-size:13px;color:{MUTED}\">1/4</div>")
    P.append(key(934, 18, 80, 28, '<span style="margin-left:14px">Freeze</span>', size=12.5, lamp=(19.5, False)))
    P.append(key(1022, 18, 60, 28, 'Reset', size=12.5))
    P.append(logo(1166, 20, 34))
    # buffer well + damage
    P.append(bufferwell())
    P.append(damage(A))
    # plates
    P.append(seamh(24, 396, 1176))
    P.append(seamv(568, 404, 155))
    P.append(seamv(881, 404, 155))
    # Buffer
    P.append(cap(28, 417.5, 'Buffer'))
    P.append(ctl(A, 56, 76, 456, pick(0.5, 0.33), 'Time', '1/4'))
    P.append(ctl(A, 56, 172, 456, pick(math.log(8) / math.log(32), 0.57), 'Repeats', '8'))
    P.append(ctl(A, 56, 268, 456, 0.5, 'Mix', '50%'))
    P.append(ctl(A, 36, 356, 455.5, pick(at(2, 0, 100, 0.5), 0.15), 'Windowing', '2%'))
    P.append(ctl(A, 36, 436, 455.5, 0.5, 'Width', '50%'))
    P.append(ctl(A, 36, 516, 455.5, pick(at(0, -24, 12), 0.5), 'Output', '0.0 dB'))
    # Break this bar
    P.append(cap(594, 417.5, 'Break this bar'))
    P.append(key(594, 432, 150, 40, 'Break this bar', size=14.5, lamp=(32, True), align='left', pad=42))
    P.append(cap(594, 500.5, 'Length', size=9.5))
    P.append(display(646, 486, 98, 24, '1 bar', size=13, pad=10, menu=True))
    P.append(cap(594, 532.5, 'Every', size=9.5))
    P.append(display(646, 520, 98, 24, '4 bars', size=13, pad=10, menu=True))
    P.append(ctl(A, 36, 786, 450, pick(0.6, 0.58), 'Amount', '60%'))
    P.append(ctl(A, 36, 846, 450, 0.5, 'Chance', '50%'))
    # Dice
    P.append(cap(898, 417.5, 'Dice'))
    P.append(cap(898, 446.5, 'Stereo', size=9.5))
    P.append(seg(984, 433, ['Unique', 'Shared'], 0, 57, h=26, size=12.5))
    P.append(key(1112, 432, 88, 26, 'Note→speed', size=12, lamp=(9, False), align='left', pad=17.5))
    P.append(cap(898, 484.5, 'Seed', size=9.5))
    P.append(display(984, 470, 120, 26, f"0<span style=\"font-family:'Barlow';font-weight:500;font-size:12px;color:{DIM};margin-left:9px\">new each run</span>", size=13, pad=8))
    P.append(cap(898, 522.5, 'Corrupt set', size=9.5))
    P.append(seg(984, 508, ['All', 'Original 3'], 0, 57, h=26, size=12.5))
    # the lower bay: Modulation
    P.append(seamh(24, 576, 1176))
    P.append(seg(24, 590, ['Modulation', 'MIDI', 'Settings'], 0, 107, h=30, size=13))
    for i, (t, xx) in enumerate((('Mod 1', 380.5), ('Mod 2', 437), ('Mod 3', 496.5), ('Mod 4', 555.5), ('Env', 615.5))):
        on = i == 0
        P.append(f"<button style=\"position:absolute;left:{xx}px;top:593px;height:21px;border:0;background:transparent;font-family:'Barlow';font-weight:500;font-size:13px;"
                 f"color:{OCHRE if on else '#c9ccd1'};" + (f"box-shadow:inset 0 -2px 0 {OCHRE}" if on else '') + f"\">{t}</button>")
    # scope
    sc = ('<svg aria-hidden="true" width="220" height="110" style="position:absolute;left:0;top:0">'
          '<line x1="0" y1="55.5" x2="220" y2="55.5" stroke="#2a2c30" stroke-width="1"></line>'
          '<path d="M12 55 L39.5 19.5 L93 90 L147 19.5 L201 90" fill="none" stroke="#b4b8be" stroke-width="1.4"></path>'
          f'<circle cx="128" cy="44.5" r="3.5" fill="{OCHRE}"></circle></svg>')
    P.append(well(24, 636, 220, 110, sc))
    P.append(cap(264, 646.5, 'Shape', size=9.5))
    icons = ['M3 9 C6 1 9 1 12 9 C15 17 18 17 21 9', 'M3 13 L8 4 L12 12 L16 4 L21 13', 'M3 13 L12 4 L12 13 L21 4',
             'M3 13 L3 4 L12 4 L12 13 L21 13 L21 4', 'M2 12 L6 12 L6 6 L10 6 L10 12 L14 12 L14 4 L18 4 L18 10 L22 10',
             'M3 10 C6 4 9 4 12 8 C15 12 18 6 21 8']
    for i, d in enumerate(icons):
        on = i == 1
        kx, ky = 264.5 + (i % 3) * 51, 654 + (i // 3) * 29
        P.append(key(kx, ky, 47, 26, f'<svg aria-hidden="true" viewBox="0 0 24 17" style="width:24px;height:17px;margin-top:3px"><path d="{d}" fill="none" stroke="{OCHRE if on else "#b4b8be"}" stroke-width="1.5"></path></svg>', on=on))
    P.append(cap(264, 728.5, 'Polarity', size=9.5))
    P.append(seg(317, 716, ['Uni', 'Bi'], 1, 45, h=24, size=12.5))
    P.append(ctl(A, 44, 484, 661.5, pick(6 / 17, 0.30), 'Rate', '1/8 sync'))
    P.append(ctl(A, 44, 584, 661.5, 0.0, 'Phase', '0°'))
    # routes
    P.append(cap(690, 647, 'Routes · 4 of 8'))
    for i, (src, dst, d) in enumerate((('Mod 1', 'Repeats', 40), ('Env', 'Corrupt', 25), ('CC 1', 'Bend', 60), ('Mod 2', 'Time', -15))):
        ry = 673.5 + i * 22
        P.append(f"<div style=\"position:absolute;left:690px;top:{ry-9}px;height:18px;line-height:18px;font-family:'Plex';font-size:12.5px;color:{LBL}\">{src}</div>")
        P.append(f'<svg aria-hidden="true" viewBox="0 0 16 10" style="position:absolute;left:756px;top:{ry-6}px;width:16px;height:10px"><path d="M0 5 H14 M10 1 L14 5 L10 9" fill="none" stroke="#8e939a" stroke-width="1.3"></path></svg>')
        P.append(f"<div style=\"position:absolute;left:782px;top:{ry-9}px;height:18px;line-height:18px;font-family:'Barlow';font-weight:500;font-size:13px;color:{LBL}\">{dst}</div>")
        P.append(f'<div style="position:absolute;left:862px;top:{ry-3}px;width:280px;height:6px;border-radius:3px;background:#111214;box-shadow:inset 0 1px 2px rgba(0,0,0,.8),0 1px 0 rgba(255,255,255,.05)"></div>')
        fx = 1002 if d >= 0 else 1002 + d * 1.4
        P.append(f'<div style="position:absolute;left:{fx}px;top:{ry-3}px;width:{abs(d)*1.4}px;height:6px;border-radius:3px;background:#a9acb0"></div>')
        P.append(f'<div style="position:absolute;left:1001.5px;top:{ry-5}px;width:1px;height:10px;background:#55585e"></div>')
        P.append(f"<div style=\"position:absolute;right:{1224-1200}px;top:{ry-9}px;height:18px;line-height:18px;font-family:'Plex';font-size:12.5px;color:{LBL}\">{'+' if d > 0 else '−'}{abs(d)}%</div>")
    # help line
    P.append(f"<div style=\"position:absolute;left:24px;top:760px;width:1176px;height:28px;box-sizing:border-box;border-radius:3px;background:linear-gradient(180deg,#0f1012,#16171a);"
             f"box-shadow:inset 0 2px 3px rgba(0,0,0,.85),0 1px 0 rgba(255,255,255,.07);display:flex;align-items:center;gap:15px;padding:0 12px;font-family:'Plex';font-size:12.5px;color:{MUTED}\">"
             f"<span style=\"color:{OCHRE}\">Break</span><span>How often the dice cut the window up. Each zone adds one: halve, jump, subdivide, audio rate, silence.</span><span style=\"flex:1\"></span>"
             f"<span style=\"margin-right:6px\">Host · 1/4</span><button style=\"border:0;background:transparent;color:{MUTED};font-family:'Plex';font-size:12.5px;border-left:1px solid #2c2d31;padding-left:12px;height:20px\">100%</button></div>")
    plate = ('<div class="gplate" style="position:absolute;left:28px;top:10px;width:1224px;height:800px;overflow:hidden;'
             'box-shadow:inset 0 1px 0 rgba(255,255,255,.10),inset 1px 0 0 rgba(255,255,255,.05),inset 0 -1px 0 rgba(0,0,0,.5)">' + ''.join(P) + '</div>')
    return ('<div style="position:relative;width:1280px;height:820px;background:#121213;overflow:hidden">'
            f'<img src="{A["rl"]}" alt="" style="position:absolute;left:10px;top:10px;width:18px;height:800px;border-radius:4px 0 0 4px">'
            + plate +
            f'<img src="{A["rr"]}" alt="" style="position:absolute;left:1252px;top:10px;width:18px;height:800px;border-radius:0 4px 4px 0">'
            '</div>')


if __name__ == '__main__':
    A = json.loads(open(sys.argv[1]).read())
    html = f'<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Splinter, Graphite</title>{helmet(A)}</head><body>{body(A)}</body></html>'
    open(sys.argv[2], 'w').write(html)
