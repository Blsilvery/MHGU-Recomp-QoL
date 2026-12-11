import sys, struct
# Prints a GMD message bank's strings in order (their index is what the game's text lookups take), for example
# eng\table\Lb_ItemBoxMsg_eng from arc_hash.py --extract (GMD type hash 0x242BB29A).
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
d = open(sys.argv[1], 'rb').read()
magic, version, language, _, labels, strings, label_size, string_size, name_size = \
    struct.unpack_from('<4sIIQIIIII', d, 0)
assert magic == b'GMD\0', magic
for i, s in enumerate(d[len(d) - string_size:].split(b'\0')[:strings]):
    print(i, repr(s.decode('utf-8', 'replace')))
