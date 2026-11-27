# Extract "#FRAME w h" ... "#END" dumps (serial command f) from a log into PGM images.
# usage: frame2pgm.py LOG OUTPREFIX  -> OUTPREFIX_N.pgm
import sys
lines = open(sys.argv[1]).read().splitlines()
n = 0; i = 0
while i < len(lines):
    if lines[i].startswith('#FRAME'):
        _, w, h = lines[i].split(); w, h = int(w), int(h)
        rows = []
        i += 1
        while i < len(lines) and not lines[i].startswith('#END'):
            if len(lines[i]) == 2 * w: rows.append(bytes.fromhex(lines[i]))
            i += 1
        out = f"{sys.argv[2]}_{n}.pgm"
        open(out, 'wb').write(f"P5 {w} {len(rows)} 255\n".encode() + b''.join(rows))
        print(out, w, len(rows)); n += 1
    i += 1
