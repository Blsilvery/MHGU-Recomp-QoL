import sys, struct
img = open(sys.argv[1], 'rb').read()
def w(a): return struct.unpack_from('<I', img, a)[0]
def cstr(a):
    e = img.index(b'\0', a); return img[a:e].decode('latin1')
for spec in sys.argv[2:]:
    f = int(spec, 16)  # function start (the +0x28 resource selector)
    lit = f + 0x18 + 8 + (w(f + 0x18) & 0xfff)   # ldr r1,[pc,#imm] at f+0x18
    tab = (f + 0x20 + 8 + w(lit)) & 0xffffffff     # add r1, pc, r1 at f+0x20
    vals = [w(tab + 4 * i) for i in range(6)]
    out = []
    for v in vals:
        out.append(f'{v:#x}' + (f' "{cstr(v)}"' if 0 < v < len(img) and img[v] >= 0x20 and img[v] < 0x7f else ''))
    print(hex(f), hex(tab), out[:2])
