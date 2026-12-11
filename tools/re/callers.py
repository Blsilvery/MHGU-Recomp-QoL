import sys, struct
# For each address: the function it is in (fstart.py's guess) and the bl/b calls to that function, each with the
# function it is in. "=addr" takes addr itself as the function start.
img = open(sys.argv[1], 'rb').read()
text_end = 0x13f1dec
words = struct.unpack_from(f'<{text_end // 4}I', img, 0)
def fstart(a):
    while a > 0 and (words[a // 4] & 0xFFFF4000) != 0xE92D4000: a -= 4
    return a
calls = {}
for i, x in enumerate(words):
    if (x >> 24) & 0xf in (0xa, 0xb) and (x >> 28) != 0xf:
        off = x & 0xffffff
        if off & 0x800000: off -= 0x1000000
        calls.setdefault(i * 4 + 8 + off * 4, []).append(i * 4)
for spec in sys.argv[2:]:
    a = int(spec.lstrip('='), 16)
    f = a if spec.startswith('=') else fstart(a)
    found = calls.get(f, [])
    print(f'{a:#x} in {f:#x}: {len(found)} callers: ' + ', '.join(f'{c:#x} (in {fstart(c):#x})' for c in found))
