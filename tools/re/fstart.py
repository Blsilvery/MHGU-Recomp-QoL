import sys, struct
img = open(sys.argv[1], 'rb').read()
def w(a): return struct.unpack_from('<I', img, a)[0]
for spec in sys.argv[2:]:
    a = int(spec, 16)
    while a > 0 and not ((w(a) & 0xFFFF4000) == 0xE92D4000): a -= 4
    print(f'{spec}: function starts at {a:#x} ({w(a):08x})')
