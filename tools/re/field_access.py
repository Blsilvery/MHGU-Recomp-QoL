import sys, capstone, re
# How the code accesses fields at offsets lo..hi of an object: offsets above 0xFFF are built with movw into a register
# and used as a register offset ([rB, rN]); smaller ones appear as immediates. Prints mnemonic counts per offset.
img = open(sys.argv[1], 'rb').read()
lo, hi = int(sys.argv[2], 16), int(sys.argv[3], 16)
text_end = 0x13f1dec
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM); md.skipdata = True
ins = list(md.disasm(img[:text_end], 0))
uses = {}
for i, x in enumerate(ins):
    m = re.match(r'(r\d+|sb|sl|fp|ip|lr), #(0x[0-9a-f]+)$', x.op_str) if x.mnemonic in ('movw', 'mov') else None
    if m and lo <= int(m.group(2), 16) < hi:
        reg, off = m.group(1), int(m.group(2), 16)
        for y in ins[i + 1:i + 8]:
            if re.search(r'\[\w+, ' + reg + r'\]', y.op_str) or (y.mnemonic.startswith('add') and y.op_str.endswith(', ' + reg)):
                uses.setdefault(off, {}).setdefault(y.mnemonic, []).append(y.address)
                break
for off in sorted(uses):
    print(hex(off), {k: (len(v), hex(v[0])) for k, v in uses[off].items()})
