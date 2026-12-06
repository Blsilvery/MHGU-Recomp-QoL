import sys, capstone, re
img = open(sys.argv[1], 'rb').read()
text_end = 0x13f1dec
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM); md.skipdata = True
ins = list(md.disasm(img[:text_end], 0))
for i, x in enumerate(ins):
    hit = None
    if x.mnemonic == 'ldrb' and '#0x4d9]' in x.op_str: hit = 'data+4d9'
    elif x.mnemonic == 'ldr' and re.search(r'#0x168\]$', x.op_str): hit = 'vt+168'
    if not hit: continue
    for y in ins[i+1:i+8]:
        if y.mnemonic.startswith('cmp') and y.op_str.endswith('#4'):
            print(f'{x.address:#x} {hit} -> {y.address:#x} {y.mnemonic} {y.op_str}')
            break
