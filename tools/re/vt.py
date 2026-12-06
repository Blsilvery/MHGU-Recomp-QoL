import sys, struct
img = open(sys.argv[1], 'rb').read()
n = int(sys.argv[2])
tabs = [int(t, 16) for t in sys.argv[3:]]
for i in range(n):
    row = [struct.unpack_from('<I', img, t + 4 * i)[0] for t in tabs]
    same = '' if len(set(row)) > 1 else '  (same)'
    print(f'{i:2d} +{4*i:#05x}: ' + '  '.join(f'{v:08x}' for v in row) + same)
