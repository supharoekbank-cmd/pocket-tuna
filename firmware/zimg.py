# Post-process generated headers: store full-screen RGB565 images zlib-compressed (flash), inflate into
# PSRAM on first use. Shells (webui.h WS_*) are cached for good; scene backgrounds (assets.h BG_*) use 2 slots.
import re, struct, zlib, sys

E = '/tmp/claude-0/-home-claude/e4345bc9-e54e-5c9a-bad9-6be3a0ec1dda/scratchpad/esp/pocket_tuna_fw/'
HOOKS = ('#ifndef PT_INFLATE_DECL\n#define PT_INFLATE_DECL\n'
         'bool pt_inflate(void *dst, uint32_t dstLen, const void *src, uint32_t srcLen);   // device: ROM tinfl, sim: zlib\n'
         'void *pt_bigAlloc(uint32_t n);                                                    // device: PSRAM\n#endif\n')


def carr(name, data):
    rows = [','.join(str(b) for b in data[i:i + 48]) for i in range(0, len(data), 48)]
    return 'const uint8_t %s[%d] PROGMEM = {\n%s};\n' % (name, len(data), ',\n'.join(rows))


def convert(path, prefix, mode):
    s = open(path).read()
    pat = re.compile(r'const uint16_t (%s\w+)\[(\d+)\] PROGMEM = \{(.*?)\};\n' % prefix, re.S)
    names = []
    def rep(m):
        n, cnt = m.group(1), int(m.group(2))
        if cnt != 360 * 426: return m.group(0)
        vals = [int(x, 16) for x in m.group(3).replace('\n', '').split(',') if x.strip()]
        z = zlib.compress(struct.pack('<%dH' % len(vals), *vals), 9)
        i = len(names); names.append((n, len(z)))
        return carr(n + '_Z', z) + '#define %s %s(%d)\n' % (n, 'wsPtr' if mode == 'ws' else 'BGI_%d' % i if False else '', i) if mode == 'ws' else carr(n + '_Z', z) + '#define %s %d\n' % (n, i)
    s2 = pat.sub(rep, s)
    if not names: print('nothing to convert in', path); return
    tab = 'Z_' + prefix.rstrip('_')
    fn = ''
    fn += 'static const uint8_t *const %s_D[%d] = {%s};\n' % (tab, len(names), ', '.join(n + '_Z' for n, _ in names))
    fn += 'static const uint32_t %s_L[%d] = {%s};\n' % (tab, len(names), ', '.join(str(l) for _, l in names))
    if mode == 'ws':
        fn += ('static uint16_t *WS_CACHE[%d];\n'
               'static const uint16_t *wsPtr(int i) {\n'
               '  if (!WS_CACHE[i]) { uint16_t *p = (uint16_t *)pt_bigAlloc(360 * 426 * 2); if (!p) return nullptr; pt_inflate(p, 360 * 426 * 2, %s_D[i], %s_L[i]); WS_CACHE[i] = p; }\n'
               '  return WS_CACHE[i];\n}\n') % (len(names), tab, tab)
    else:
        fn += ('static uint16_t *BG_SLOT[2]; static int8_t BG_SLOTI[2] = {-1, -1}; static uint8_t BG_NEXT = 0;\n'
               'static const uint16_t *bgPtr(int i) {   // 2 decoded backgrounds kept in PSRAM\n'
               '  for (int k = 0; k < 2; k++) if (BG_SLOTI[k] == i) return BG_SLOT[k];\n'
               '  int k = BG_NEXT; BG_NEXT ^= 1;\n'
               '  if (!BG_SLOT[k]) BG_SLOT[k] = (uint16_t *)pt_bigAlloc(360 * 426 * 2);\n'
               '  if (!BG_SLOT[k]) return nullptr;\n'
               '  pt_inflate(BG_SLOT[k], 360 * 426 * 2, %s_D[i], %s_L[i]); BG_SLOTI[k] = i; return BG_SLOT[k];\n}\n') % (tab, tab)
    # hooks right after the first #pragma once / includes
    k = s2.find('\n', s2.find('#pragma once')) + 1
    s2 = s2[:k] + HOOKS + s2[k:] + fn
    open(path, 'w').write(s2)
    print(path, len(names), 'images ->', sum(l for _, l in names) // 1024, 'KB')


if __name__ == '__main__':
    which = sys.argv[1:] or ['ws', 'bg']
    if 'ws' in which: convert(E + 'webui.h', 'WS_', 'ws')
    if 'bg' in which: convert(E + 'assets.h', 'BG_', 'bg')
