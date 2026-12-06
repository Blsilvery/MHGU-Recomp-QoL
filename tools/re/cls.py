import sys, struct, re
# class name -> DTI (via the DTI constructor's string ref) -> GetDTI (ldr r0,[pc,#4]; ldr r0,[pc,r0]; bx lr) -> vtable (GetDTI at slot 5)
img = open(sys.argv[1], 'rb').read()
text_end = 0x13f1dec
n = text_end // 4
words = struct.unpack_from(f'<{n}I', img, 0)
allw = struct.unpack_from(f'<{len(img)//4}I', img, 0)
def w(a): return struct.unpack_from('<I', img, a)[0]
def find_str(name):
    return [m.start() for m in re.finditer(re.escape(name.encode()) + b'\0', img) if img[m.start()-1] == 0]
# all pc-relative add uses -> effective address, and ldr GOT uses
lit = {}
adds, ldrs = {}, {}
for i, x in enumerate(words):
    a = i * 4
    if (x & 0x0F7F0000) == 0x051F0000:
        imm = x & 0xfff
        L = a + 8 + (imm if x & 0x800000 else -imm)
        if 0 <= L < len(img) - 4: lit[(x >> 12) & 15] = (w(L), i, L)
        continue
    kind = None
    if (x & 0x0FFF0FF0) == 0x079F0000: kind = ldrs
    elif (x & 0x0FFF0FF0) == 0x008F0000: kind = adds
    if kind is not None:
        rm = x & 15
        if rm in lit and i - lit[rm][1] < 64:
            eff = (a + 8 + lit[rm][0]) & 0xffffffff
            kind.setdefault(eff, []).append(a)
getdti = {}
for i in range(n - 3):
    if words[i] == 0xe59f0004 and (words[i+1] & 0xFFFFFFF0) == 0xe79f0000 and words[i+2] == 0xe12fff1e:
        L = i * 4 + 8 + 4
        slot = (i * 4 + 4 + 8 + w(L)) & 0xffffffff
        getdti.setdefault(slot, []).append(i * 4)
fnslot = {}
for i, x in enumerate(allw):
    fnslot.setdefault(x, []).append(i * 4)
for name in sys.argv[2:]:
    for s in find_str(name):
        for use in adds.get(s, []):
            # the DTI object: the GOT slot loaded into r0 just before the bl to the DTI ctor
            got = None
            for slot, us in ldrs.items():
                if any(0 < use - u < 24 and ((w(u) >> 12) & 15) == 0 for u in us) and slot > text_end: got = slot
            fns = getdti.get(got, [])
            vts = [v - 0x14 for f in fns for v in fnslot.get(f, []) if v > text_end]
            print(f'{name}: str {s:#x} ctor-use {use:#x} dti-got {got and hex(got)} getdti {[hex(f) for f in fns]} vtable {[hex(v) for v in vts]}')
