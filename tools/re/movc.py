import sys, struct
# find movw/movt pairs building given 32-bit constants (same register, within 8 instructions)
img = open(sys.argv[1], 'rb').read()
text_end = 0x13f1dec
words = struct.unpack_from(f'<{text_end//4}I', img, 0)
targets = {int(t, 16) for t in sys.argv[2:]}
lo = {}
for i, x in enumerate(words):
    if (x & 0x0FF00000) == 0x03000000:  # movw
        rd = (x >> 12) & 15; imm = ((x >> 4) & 0xf000) | (x & 0xfff)
        lo[rd] = (imm, i)
    elif (x & 0x0FF00000) == 0x03400000:  # movt
        rd = (x >> 12) & 15; imm = ((x >> 4) & 0xf000) | (x & 0xfff)
        if rd in lo and i - lo[rd][1] < 12:
            v = (imm << 16) | lo[rd][0]
            if v in targets: print(f'{i*4:#x}: r{rd} = {v:#x}')
