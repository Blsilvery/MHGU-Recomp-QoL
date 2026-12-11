import sys, struct
# A resource id (as the game's sFestaFileLoader lookup 0x152960 takes it) -> its path hash and type hash. The table is
# 8 bytes an id: the path's hash (~crc32 of the path, see arc_hash.py) and the type's (~crc32 of the class name).
img = open(sys.argv[1], 'rb').read()
def w(a): return struct.unpack_from('<I', img, a)[0]
# 0x152960: "add r0, pc, r0" at 0x15297C with the literal at 0x1529A0
table = (0x15297C + 8 + w(0x1529A0)) & 0xffffffff
for spec in sys.argv[2:]:
    rid = int(spec, 16)
    path, kind = w(table + rid * 8), w(table + rid * 8 + 4)
    print(f'{rid:#x}: path hash {path:#010x}, type hash {kind:#010x}')
