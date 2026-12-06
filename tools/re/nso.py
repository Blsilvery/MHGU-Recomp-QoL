import struct, sys, lz4.block
src, dst = sys.argv[1], sys.argv[2]
b = open(src, 'rb').read()
assert b[:4] == b'NSO0'
flags = struct.unpack_from('<I', b, 0xC)[0]
segs = []
for i, off in enumerate((0x10, 0x20, 0x30)):
    foff, moff, size = struct.unpack_from('<III', b, off)
    csize = struct.unpack_from('<I', b, 0x60 + 4 * i)[0]
    segs.append((foff, moff, size, csize, flags >> i & 1))
bss = struct.unpack_from('<I', b, 0x3C)[0]
end = max(m + s for _, m, s, _, _ in segs)
img = bytearray(end)
for foff, moff, size, csize, comp in segs:
    data = b[foff:foff + csize]
    if comp: data = lz4.block.decompress(data, uncompressed_size=size)
    img[moff:moff + size] = data
    print(hex(moff), hex(size))
open(dst, 'wb').write(img)
