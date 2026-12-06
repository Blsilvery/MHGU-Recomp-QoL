import sys, struct, capstone
# find BL callers of a target; print the few instructions before each call
img = open(sys.argv[1], 'rb').read()
target = int(sys.argv[2], 16)
before = int(sys.argv[3]) if len(sys.argv) > 3 else 8
text_end = 0x13f1dec
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
hits = []
for a in range(0, text_end, 4):
    w = struct.unpack_from('<I', img, a)[0]
    if (w >> 24) & 0xf in (0xa, 0xb) and (w >> 28) != 0xf:
        off = w & 0xffffff
        if off & 0x800000: off -= 0x1000000
        if a + 8 + off * 4 == target: hits.append(a)
print(len(hits), 'callers')
for a in hits:
    print('----', hex(a))
    for ins in md.disasm(img[a - before * 4:a + 4], a - before * 4):
        print(f'{ins.address:8x}: {ins.mnemonic:8} {ins.op_str}')
