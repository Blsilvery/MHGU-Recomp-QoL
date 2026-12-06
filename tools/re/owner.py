import sys, struct
# function -> vtables containing it -> nearby GetDTI -> DTI GOT slot -> class name (from the DTI constructor)
img = open(sys.argv[1], 'rb').read()
text_end = 0x13f1dec
def w(a): return struct.unpack_from('<I', img, a)[0]
allw = struct.unpack_from(f'<{len(img)//4}I', img, 0)
words = allw[:text_end // 4]
lit = {}; ldr_uses = {}; add_uses = {}
for i, x in enumerate(words):
    a = i * 4
    if (x & 0x0F7F0000) == 0x051F0000:
        imm = x & 0xfff
        L = a + 8 + (imm if x & 0x800000 else -imm)
        if 0 <= L < len(img) - 4: lit[(x >> 12) & 15] = (w(L), i)
        continue
    if (x & 0x0FFF0FF0) in (0x079F0000, 0x008F0000):
        rm = x & 15
        if rm in lit and i - lit[rm][1] < 64:
            eff = (a + 8 + lit[rm][0]) & 0xffffffff
            (ldr_uses if (x & 0x0FFF0FF0) == 0x079F0000 else add_uses).setdefault(eff, []).append(a)
add_at = {}
for eff, us in add_uses.items():
    for u in us: add_at[u] = eff
def getdti_slot(f):
    if f >= text_end - 12: return None
    if w(f) == 0xe59f0004 and (w(f+4) & 0xFFFFFFF0) == 0xe79f0000 and w(f+8) == 0xe12fff1e:
        return (f + 4 + 8 + w(f + 12)) & 0xffffffff
def name_of(slot):
    for u in ldr_uses.get(slot, []):
        if ((w(u) >> 12) & 15) != 0: continue
        for d in range(4, 28, 4):
            if u + d in add_at:
                eff = add_at[u + d]
                if text_end < eff < len(img):
                    s = img[eff:img.index(b'\0', eff)]
                    if s and all(32 <= c < 127 for c in s): return s.decode()
    return None
for spec in sys.argv[2:]:
    f = int(spec, 16)
    for i, x in enumerate(allw):
        if x != f or i * 4 < text_end: continue
        v = i * 4
        for back in range(0, 0x800, 4):
            s = getdti_slot(allw[(v - back) // 4])
            if s:
                print(f'{f:#x}: vtable slot {v:#x}, GetDTI at {v-back:#x} (vtable {v-back-0x14:#x}, +{back+0x14:#x}) -> {name_of(s)}')
                break
