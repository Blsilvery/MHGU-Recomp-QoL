import sys, struct
# Precise pc-relative resolver: "ldr rY, [pc, #imm]" loads a literal; a later "ldr rX, [pc, rY]" (GOT load) or
# "add rX, pc, rY" (address) uses it. Prints uses whose effective address is one of the targets.
img = open(sys.argv[1], 'rb').read()
targets = {int(t, 16) for t in sys.argv[2:]}
text_end = 0x13f1dec
words = struct.unpack_from(f'<{text_end // 4}I', img, 0)
lit = {}  # reg -> (value, index)
for i, w in enumerate(words):
    a = i * 4
    if (w & 0x0F7F0000) == 0x051F0000:  # ldr rt, [pc, #imm]
        imm = w & 0xfff
        L = a + 8 + (imm if w & 0x800000 else -imm)
        if 0 <= L < len(img) - 4:
            lit[(w >> 12) & 15] = (struct.unpack_from('<I', img, L)[0], i)
        continue
    kind = None
    if (w & 0x0FFF0FF0) == 0x079F0000: kind = 'ldr'
    elif (w & 0x0FFF0FF0) == 0x008F0000: kind = 'add'
    if kind:
        rm = w & 15
        if rm in lit and i - lit[rm][1] < 64:
            eff = (a + 8 + lit[rm][0]) & 0xffffffff
            if eff in targets:
                print(f'{a:#x} {kind} -> {eff:#x}')
