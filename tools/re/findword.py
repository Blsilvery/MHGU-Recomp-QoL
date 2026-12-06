import sys, struct
img = open(sys.argv[1], 'rb').read()
n = len(img) // 4
words = struct.unpack_from(f'<{n}I', img, 0)
targets = {int(t, 16) for t in sys.argv[2:]}
for i, w in enumerate(words):
    if w in targets: print(f'{w:#x} at {i*4:#x}')
