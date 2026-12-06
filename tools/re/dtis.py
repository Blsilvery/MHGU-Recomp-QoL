import sys, struct, re
img = open(sys.argv[1], 'rb').read()
text_end = 0x13f1dec
n = text_end // 4
words = struct.unpack_from(f'<{n}I', img, 0)
def w(a): return struct.unpack_from('<I', img, a)[0]
lit = {}; adds = {}; ldrs = {}
for i, x in enumerate(words):
    a = i * 4
    if (x & 0x0F7F0000) == 0x051F0000:
        imm = x & 0xfff
        L = a + 8 + (imm if x & 0x800000 else -imm)
        if 0 <= L < len(img) - 4: lit[(x >> 12) & 15] = (w(L), i)
        continue
    kind = None
    if (x & 0x0FFF0FF0) == 0x079F0000: kind = ldrs
    elif (x & 0x0FFF0FF0) == 0x008F0000: kind = adds
    if kind is not None:
        rm = x & 15
        if rm in lit and i - lit[rm][1] < 64:
            kind.setdefault((a + 8 + lit[rm][0]) & 0xffffffff, []).append(a)
pat = re.compile(sys.argv[2].encode())
for m in re.finditer(rb'(?<=\0)[\x20-\x7e]+(?=\0)', img[0x13f2000:]):
    if not pat.fullmatch(m.group()): continue
    s = 0x13f2000 + m.start()
    for use in adds.get(s, []):
        got = None
        for slot, us in ldrs.items():
            if slot > text_end and any(0 < use - u < 24 and ((w(u) >> 12) & 15) == 0 for u in us): got = slot
        others = [hex(u) for u in ldrs.get(got, []) if not (0 < use - u < 24)] if got else []
        print(m.group().decode(), hex(use), 'got', got and hex(got), 'other uses', others)
