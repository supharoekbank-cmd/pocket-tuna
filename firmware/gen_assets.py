# Generates assets.h, icons.h, fonts.h for Pocket Tuna firmware (round 1)
import re, base64, io, cairosvg
from PIL import Image, ImageFont

S = '/tmp/claude-0/-home-claude/e4345bc9-e54e-5c9a-bad9-6be3a0ec1dda/scratchpad/'
E = S + 'esp/'
OUT = E + 'pocket_tuna_fw/'
KEY = 0xF81F


def c565(r, g, b):
    v = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
    return 0xF81E if v == KEY else v


def carr(name, vals, typ='uint16_t', fmt='0x%04X', per=24):
    lines = [','.join(fmt % v for v in vals[i:i + per]) for i in range(0, len(vals), per)]
    return 'const %s %s[%d] PROGMEM = {\n%s};\n' % (typ, name, len(vals), ',\n'.join(lines))


# ---------------- backgrounds + sprites
src = open(S + 'bgimg.js').read()
scenes = ['rpg', 'living', 'bathp', 'cozy', 'cabin']
a = '#pragma once\n#include <Arduino.h>\n#define KEY 0xF81F\n#define BG_W 360\n#define BG_H 426\n'
for k in scenes:
    d = re.search(k + r":'data:image/png;base64,([^']*)'", src).group(1)
    im = Image.open(io.BytesIO(base64.b64decode(d))).convert('RGB').resize((360, 426), Image.NEAREST)
    a += carr('BG_' + k.upper(), [c565(*p) for p in im.getdata()])
D = S + 'chars/characters/Idle/Idle/rotations/'
bb = (6, 9, 59, 55)
for nm, f in (('BEAR_S', 'south.png'), ('BEAR_W', 'west.png')):
    im = Image.open(D + f).convert('RGBA').crop(bb).resize((80, 69), Image.NEAREST)
    a += carr(nm, [KEY if p[3] < 128 else c565(*p[:3]) for p in im.getdata()])
a += 'const int SPR_W=80,SPR_H=69;\n'
SPN = ['cat', 'dog', 'hamster', 'bird', 'chicken', 'otter', 'bear', 'tiger', 'monkey', 'rabbit']
STN = ['happy', 'hungry', 'sleep', 'sick', 'sad', 'dirty', 'tired', 'angry', 'sulk', 'sorrow', 'cry', 'coax', 'dead']
import json as _j
IDS = list(_j.load(open(E + 'sprites3/ids.json')).keys())
R3 = E + 'sprites3/'
def rle(name, path):
    im = Image.open(path).convert('RGBA'); w, h = im.size; px = im.load()
    spans, pix = [], []
    for y in range(h):
        x = 0
        while x < w:
            if px[x, y][3] < 128: x += 1; continue
            x0 = x
            while x < w and px[x, y][3] >= 128 and x - x0 < 255: pix.append(c565(*px[x, y][:3])); x += 1
            spans += [y, x0, x - x0]
    out = carr(name + '_S', spans or [0], 'uint8_t', '%d', 60) + carr(name + '_P', pix or [0])
    return out + 'const RImg %s={%d,%s_S,%s_P};\n' % (name, len(spans) // 3, name, name)
a += 'struct RImg{uint16_t n;const uint8_t*sp;const uint16_t*px;};\n'
tb, tw = [], []
for si, sp in enumerate(SPN):
    tb.append('{' + ','.join('&RB_%d_%d' % (si, k) for k in range(13)) + '}')
    for k, st in enumerate(STN): a += rle('RB_%d_%d' % (si, k), R3 + 'b_%s_%s.png' % (sp, st))
    tw.append('{' + ','.join('&RW_%d_%d' % (si, k) for k in range(len(IDS))) + '}')
    for k, idn in enumerate(IDS): a += rle('RW_%d_%d' % (si, k), R3 + 'w_%s_%s.png' % (sp, idn))
a += 'const RImg* const RBASE[10][13]={' + ',\n'.join(tb) + '};\n'
a += '#define NWID %d\n' % len(IDS)
a += 'const RImg* const RWEAR[10][NWID]={' + ',\n'.join(tw) + '};\n'
a += 'const char* const WID[NWID]={' + ','.join('"%s"' % x for x in IDS) + '};\n'

open(OUT + 'assets.h', 'w').write(a)

# ---------------- icons (RGB565 + 8-bit alpha)
icons = []  # (name, RGBA image)


def emoji(ch, size):
    f = ImageFont.truetype('/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf', 109)
    im = Image.new('RGBA', (160, 160), (0, 0, 0, 0))
    from PIL import ImageDraw
    ImageDraw.Draw(im).text((10, 10), ch, font=f, embedded_color=True)
    im = im.crop(im.getbbox())
    w, h = im.size
    s = size / max(w, h)
    return im.resize((max(1, round(w * s)), max(1, round(h * s))), Image.LANCZOS)


def svg(paths, size, color='#ffffff', sw=2.2, fill=False):
    st = ('fill="%s" stroke="none"' % color) if fill else ('fill="none" stroke="%s" stroke-width="%s" stroke-linecap="round" stroke-linejoin="round"' % (color, sw))
    x = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="%d" height="%d"><g %s>%s</g></svg>' % (size, size, st, paths)
    return Image.open(io.BytesIO(cairosvg.svg2png(bytestring=x.encode()))).convert('RGBA')


EMO = ['🍚', '🐟', '🥛', '🍎', '🍳', '🍗', '🍦', '🍣', '🎂',
       '⚽', '🧶', '🦆', '🏐', '🚗', '🧸', '🪁', '🤖',
       '🛁', '🧼', '🪥', '🚽', '🪮', '✂️', '🫧',
       '💊', '🌡️', '🩹', '🍊', '🍯',
       '🌙', '😴', '🎵', '🧣', '🛏️',
       '🔒', '⭐', '💩', '🫧',
       '📖', '✅', '💧', '⏰', '⏱️', '🎮', '🎈', '🐶', '🐱', '🐰', '🐼', '🐸', '🐵', '🐯', '🐷', '🍓', '🌸', '🍪', '🐣', '🏆', '📅', '🌞', '⚙️', '📝', '📻', '👫']
for i, e in enumerate(EMO):
    icons.append(('EMO%d' % i, emoji(e, 72)))
icons.append(('EMO_BIG_STAR', emoji('⭐', 24)))
icons.append(('EMO_SMALL', emoji('🍚', 34)))
CAT = {
    'food': '<path d="M5 11h14a7 7 0 0 1-14 0z"/><path d="M9 7c0-1.5 1.5-1.5 1.5-3M14 7c0-1.5 1.5-1.5 1.5-3"/>',
    'toy': '<circle cx="12" cy="12" r="8"/><path d="M4.5 9.5c5 2 10 2 15 0M4.5 14.5c5-2 10-2 15 0"/>',
    'hyg': '<path d="M12 3c3 4 6 6.5 6 10a6 6 0 0 1-12 0c0-3.5 3-6 6-10z"/>',
    'med': '<path d="M8 16l8-8a3.5 3.5 0 0 1 5 5l-8 8a3.5 3.5 0 0 1-5-5z"/><path d="M10.5 10.5l5 5"/>',
    'sleep': '<path d="M20 14.5A8 8 0 0 1 9.5 4 8 8 0 1 0 20 14.5z"/>',
}
for k in ['food', 'toy', 'hyg', 'med', 'sleep']:
    icons.append(('CAT_' + k.upper(), svg(CAT[k], 60, sw=2)))
TAB = {
    'home': '<path d="M4 11 12 4l8 7M6 9.5V20h12V9.5"/>',
    'care': '<path d="M12 20s-7-4.4-7-10a4 4 0 0 1 7-2.5A4 4 0 0 1 19 10c0 5.6-7 10-7 10z"/>',
    'wear': '<path d="M9 4 4 7l2 4 2-1v10h8V10l2 1 2-4-5-3a3 3 0 0 1-6 0z"/>',
    'scene': '<rect x="3" y="5" width="18" height="14" rx="2"/><path d="m4 17 5-6 4 4 3-3 4 5"/><circle cx="16" cy="9" r="1.3"/>',
    'info': '<circle cx="12" cy="12" r="8"/><path d="M12 11v5M12 8v.5"/>',
    'menu': '<rect x="4" y="4" width="6" height="6" rx="1"/><rect x="14" y="4" width="6" height="6" rx="1"/><rect x="4" y="14" width="6" height="6" rx="1"/><rect x="14" y="14" width="6" height="6" rx="1"/>',
}
for k in ['home', 'care', 'wear', 'scene', 'info', 'menu']:
    icons.append(('TAB_' + k.upper(), svg(TAB[k], 60, sw=2)))
icons.append(('FAB', svg(TAB['menu'], 46, sw=2.4)))
icons.append(('TAB_GAME', svg('<rect x="3" y="8" width="18" height="10" rx="5"/><path d="M8 11v4M6 13h4"/><circle cx="16" cy="12" r=".8"/><circle cx="18" cy="14" r=".8"/>', 56, sw=2)))
HUD = [('HUD_FOOD', '#ff9f43', '<path d="M1 5.5h10a5 5 0 0 1-10 0z"/><rect x="3" y="1" width="1.6" height="3.2" rx=".8"/><rect x="7.2" y="1" width="1.6" height="3.2" rx=".8"/>'),
       ('HUD_FUN', '#ff6b9a', '<path d="M6 11S1 7.6 1 4.3A2.6 2.6 0 0 1 6 3a2.6 2.6 0 0 1 5 1.3C11 7.6 6 11 6 11z"/>'),
       ('HUD_EN', '#ffd447', '<path d="M7.2 0 2 7h3.4l-1 5L10 5H6.6z"/>'),
       ('HUD_CLEAN', '#5fd3ff', '<path d="M6 .5C8 3.5 10 5.5 10 8a4 4 0 0 1-8 0c0-2.5 2-4.5 4-7.5z"/>')]
for nm, col, p in HUD:
    x = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 12 12" width="26" height="26"><g fill="%s">%s</g></svg>' % (col, p)
    icons.append((nm, Image.open(io.BytesIO(cairosvg.svg2png(bytestring=x.encode()))).convert('RGBA')))

h = '#pragma once\n#include <Arduino.h>\nstruct Icon{uint16_t w,h;const uint16_t*px;const uint8_t*a;};\n'
for nm, im in icons:
    w, hh = im.size
    px = list(im.getdata())
    h += carr(nm + '_PX', [c565(*p[:3]) for p in px])
    h += carr(nm + '_A', [p[3] for p in px], 'uint8_t', '%d', 40)
    h += 'const Icon %s={%d,%d,%s_PX,%s_A};\n' % (nm, w, hh, nm, nm)
h += 'const Icon* const EMOJI[]={%s};\n' % ','.join('&EMO%d' % i for i in range(len(EMO)))
open(OUT + 'icons.h', 'w').write(h)

# ---------------- fonts (4-bit alpha, Thai + Latin)
CHARS = [chr(c) for c in range(32, 127)] + [chr(c) for c in range(0x0E01, 0x0E5C) if c not in range(0x0E3B, 0x0E3F)] + list('·…‹›–—°×−')


def font(name, size):
    th = ImageFont.truetype(E + 'fonts/NotoSansThai.ttf', size, layout_engine=ImageFont.Layout.BASIC)
    th.set_variation_by_name('Bold')
    la = ImageFont.truetype(E + 'fonts/NotoSans.ttf', size, layout_engine=ImageFont.Layout.BASIC)
    la.set_variation_by_name('Bold')
    asc = th.getmetrics()[0]
    glyphs, bits = [], []
    for ch in CHARS:
        f = th if 0x0E00 <= ord(ch) <= 0x0E7F else la
        try:
            m, (ox, oy) = f.getmask2(ch, mode='L')
        except Exception:
            continue
        im = Image.frombytes('L', m.size, bytes(m)) if m.size[0] and m.size[1] else None
        adv = round(f.getlength(ch))
        if im is None or im.getbbox() is None:
            glyphs.append((ord(ch), 0, 0, 0, 0, adv, len(bits)))
            continue
        x0, y0, x1, y1 = im.getbbox()
        im = im.crop((x0, y0, x1, y1))
        w, hh = im.size
        off = len(bits)
        px = list(im.getdata())
        for i in range(0, len(px), 2):
            a = px[i] >> 4
            b = (px[i + 1] >> 4) if i + 1 < len(px) else 0
            bits.append((a << 4) | b)
        glyphs.append((ord(ch), ox + x0, oy + y0, w, hh, adv, off))
    glyphs.sort(key=lambda g: g[0])
    s = carr(name + '_BITS', bits, 'uint8_t', '%d', 40)
    s += 'const Glyph %s_G[%d] PROGMEM={\n%s};\n' % (name, len(glyphs), ',\n'.join('{%d,%d,%d,%d,%d,%d,%d}' % g for g in glyphs))
    s += 'const Font %s={%s_G,%s_BITS,%d,%d,%d};\n' % (name, name, name, len(glyphs), size, asc)
    return s


fh = '#pragma once\n#include <Arduino.h>\nstruct Glyph{uint16_t cp;int8_t x,y;uint8_t w,h,adv;uint32_t off;};\nstruct Font{const Glyph*g;const uint8_t*bits;uint16_t n;uint8_t size,asc;};\n'
for nm, sz in (('F16', 16), ('F20', 20), ('F26', 26), ('F32', 32)):
    fh += font(nm, sz)
CHARS = list('0123456789:.-/ ')
fh += font('F72', 72)
open(OUT + 'fonts.h', 'w').write(fh)
print('ok', len(icons), 'icons')
