import sys, struct, capstone
img = open(sys.argv[1], 'rb').read()
target = int(sys.argv[2], 16); near = int(sys.argv[3], 16); back = int(sys.argv[4])
text_end = 0x13f1dec
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
def bl_target(a):
    w = struct.unpack_from('<I', img, a)[0]
    if (w >> 24) & 0xf in (0xa, 0xb) and (w >> 28) != 0xf:
        off = w & 0xffffff
        if off & 0x800000: off -= 0x1000000
        return a + 8 + off * 4
    return None
for a in range(0, text_end, 4):
    if bl_target(a) != target: continue
    hits = [b for b in range(a - 4 * back, a, 4) if bl_target(b) == near]
    if hits: print(hex(a), 'near', [hex(h) for h in hits])
