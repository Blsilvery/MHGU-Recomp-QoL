import sys, capstone
img = open(sys.argv[1], 'rb').read()
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM); md.skipdata = True
for spec in sys.argv[2:]:
    a, n = spec.split(':') if ':' in spec else (spec, '80')
    a, n = int(a, 16), int(n)
    print(f'---- {a:#x}')
    for ins in md.disasm(img[a:a + n * 4], a):
        print(f'{ins.address:8x}: {ins.mnemonic:8} {ins.op_str}')
