import sys, capstone
# Instructions in lo..hi that access a field at an immediate offset ("[rN, #off]"), optionally only those whose
# mnemonic starts with a prefix (str: the writes, ldrb: byte reads...). Offsets above 0xFFF go through a register:
# field_access.py finds those.
#   field_ops.py main.bin 808 0 13f1dec str
img = open(sys.argv[1], 'rb').read()
off, lo, hi = (int(x, 16) for x in sys.argv[2:5])
prefix = sys.argv[5] if len(sys.argv) > 5 else ''
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM); md.skipdata = True
tag = f'#{off:#x}]'
for ins in md.disasm(img[lo:hi], lo):
    if tag in ins.op_str and ins.mnemonic.startswith(prefix):
        print(f'{ins.address:8x}: {ins.mnemonic:8} {ins.op_str}')
