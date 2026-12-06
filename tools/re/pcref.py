import sys, struct, capstone
# find pc-relative references (literal pool + "add rX, pc, rY" / "ldr rX, [pc, rY]") to a target address
img = open(sys.argv[1], 'rb').read()
targets = [int(t, 16) for t in sys.argv[2:]]
text_end = 0x13f1dec
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
for L in range(0, text_end, 4):
    v = struct.unpack_from('<i', img, L)[0]
    for t in targets:
        A = t - v - 8
        if L - 4096 <= A < L and A % 4 == 0:
            ins = next(md.disasm(img[A:A + 4], A), None)
            if ins and 'pc' in ins.op_str and ins.mnemonic in ('add', 'ldr'):
                print(f'target {t:#x}: {A:#x} {ins.mnemonic} {ins.op_str}  (literal @{L:#x})')
