import sys, struct
# Prints an rCommonScript (as arc_hash.py --extract writes it): a float version and a line count, then each line as
# its number (u32), an opcode (u8) and string arguments, NUL-terminated. The interpreter is 0x3D17F8; it evaluates an
# argument with 0x3D0FD4, where the symbols in brackets ([ITEM_BOX], [VILLAGE_NO]...) get their values.
d = open(sys.argv[1], 'rb').read()
version, count = struct.unpack_from('<fI', d, 0)
print(f'version {version}, {count} lines')
at = 8
for n in range(count):
    assert struct.unpack_from('<I', d, at)[0] == n, (n, at)
    op = d[at + 4]
    if n + 1 < count:
        following = struct.pack('<I', n + 1)
        end = d.find(following, at + 5)
        while end > 0 and d[end - 1] != 0: end = d.find(following, end + 1)  # (the next line follows a NUL)
    else:
        end = len(d)
    strings = [s.decode('latin1') for s in d[at + 5:end].split(b'\0')[:-1]]
    print(f'{n:4d}  {op:02x}  ' + ' | '.join(strings))
    at = end
