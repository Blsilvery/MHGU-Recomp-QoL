import sys, struct
# resolve "ldr rX, [pc, #imm]" at address A followed by "ldr/add rX, [pc, rX]" at B: prints literal, effective, *effective
img = open(sys.argv[1], 'rb').read()
def w(a): return struct.unpack_from('<I', img, a)[0]
for spec in sys.argv[2:]:
    if ',' in spec:
        lit, use = (int(x, 16) for x in spec.split(','))
        eff = (use + 8 + w(lit)) & 0xffffffff
        print(f'lit {lit:#x}={w(lit):#x} -> {eff:#x}', f'*={w(eff):#x}' if eff < len(img) else '')
    else:
        a = int(spec, 16); print(f'{a:#x}: ' + ' '.join(f'{w(a + 4 * i):08x}' for i in range(8)))
