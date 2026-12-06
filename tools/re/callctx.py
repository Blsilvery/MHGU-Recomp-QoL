import sys, struct, capstone
# BL callers of a target within [lo, hi): the instructions around each call
img = open(sys.argv[1], 'rb').read()
target = int(sys.argv[2], 16); lo = int(sys.argv[3], 16); hi = int(sys.argv[4], 16)
before = int(sys.argv[5]) if len(sys.argv) > 5 else 4
after = int(sys.argv[6]) if len(sys.argv) > 6 else 10
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM); md.skipdata = True
for a in range(lo, hi, 4):
    w = struct.unpack_from('<I', img, a)[0]
    if (w >> 24) & 0xf in (0xa, 0xb) and (w >> 28) != 0xf:
        off = w & 0xffffff
        if off & 0x800000: off -= 0x1000000
        if a + 8 + off * 4 == target:
            fs = a
            while fs > 0 and (struct.unpack_from('<I', img, fs)[0] & 0xFFFF4000) != 0xE92D4000: fs -= 4
            print(f'---- {a:#x} (in {fs:#x})')
            for ins in md.disasm(img[a - before * 4:a + after * 4], a - before * 4):
                print(f'{ins.address:8x}: {ins.mnemonic:8} {ins.op_str}')
