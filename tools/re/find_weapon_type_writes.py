import sys, capstone
img = open(sys.argv[1], 'rb').read()
text_end = 0x13f1dec
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM); md.skipdata = True
for x in md.disasm(img[:text_end], 0):
    if x.mnemonic.startswith('strb') and '#0x4d4]' in x.op_str:
        print(f'{x.address:#x} {x.mnemonic} {x.op_str}')
