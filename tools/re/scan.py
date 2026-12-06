import sys, re, capstone, struct
# scan text for instructions whose op_str matches a regex; also resolve the global (GOT) that the window
# manager pointer comes from, so hits can be filtered by a preceding load of it
img = open(sys.argv[1], 'rb').read()
pat = re.compile(sys.argv[2])
mnem = sys.argv[3] if len(sys.argv) > 3 else None
text_end = 0x13f1dec
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
md.skipdata = True
for ins in md.disasm(img[:text_end], 0):
    if mnem and not ins.mnemonic.startswith(mnem): continue
    if pat.search(ins.op_str):
        print(f'{ins.address:8x}: {ins.mnemonic:8} {ins.op_str}')
