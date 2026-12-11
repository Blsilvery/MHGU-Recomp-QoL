import sys, os, struct, zlib
# Finds files in the game's archives (MT Framework ARC) by type hash and path hash, as res_id.py gives them:
#   arc_hash.py <romfs/nativeNX folder> <type hash> [path hash ...] [--list] [--extract <folder>]
# A path hash is ~crc32 of the entry's name as the archive stores it (for example "script\facility_camera_motion");
# a type hash, ~crc32 of the class name. --list prints every entry of the type; --extract writes the matches unpacked.
args = sys.argv[1:]
listing = '--list' in args
extract = args[args.index('--extract') + 1] if '--extract' in args else None
args = [a for i, a in enumerate(args) if a != '--list' and a != '--extract' and (i == 0 or args[i - 1] != '--extract')]
root, kind, targets = args[0], int(args[1], 16), {int(t, 16) for t in args[2:]}
for folder, _, files in os.walk(root):
    for f in sorted(files):
        if not f.endswith('.arc'): continue
        path = os.path.join(folder, f)
        with open(path, 'rb') as fh: arc = fh.read()
        if arc[:4] != b'ARC\0': continue
        for i in range(struct.unpack_from('<H', arc, 6)[0]):
            o = 12 + i * 0x50
            name = arc[o:o + 0x40].split(b'\0')[0].decode('latin1')
            typ, size, flags, at = struct.unpack_from('<4I', arc, o + 0x40)
            if typ != kind: continue
            hashed = ~zlib.crc32(name.encode('latin1')) & 0xffffffff
            if listing or hashed in targets:
                print(f'{hashed:#010x} {os.path.relpath(path, root)} {name}')
            if extract and hashed in targets:
                data = zlib.decompress(arc[at:at + size])
                out = os.path.join(extract, name.replace(chr(92), '_') + '.bin')
                with open(out, 'wb') as fh: fh.write(data)
                print(f'  -> {out} ({len(data)} bytes)')
