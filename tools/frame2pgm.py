# Extract "#FRAME w h" ... "#END" dumps (serial command f) from a log into PGM images.
# usage: frame2pgm.py LOG OUTPREFIX  -> OUTPREFIX_N.pgm
import sys
lines = open(sys.argv[1]).read().splitlines()
n = 0; i = 0
while i < len(lines):
    if lines[i].startswith('#FRAME'):
        _, w, h = lines[i].split(); w, h = int(w), int(h)
        rows = []; boxes = []
        i += 1
        while i < len(lines) and not lines[i].startswith('#END'):
            if len(lines[i]) == 2 * w: rows.append(bytes.fromhex(lines[i]))
            elif lines[i].startswith('#CAND'):
                x0, y0, x1, y1 = (int(v) // 2 for v in lines[i].split()[1:5])  # full-res -> dump scale
                boxes.append((x0, y0, x1, y1, lines[i].split()[5]))
            i += 1
        img = bytearray(b''.join(rows)); hgt = len(rows)
        for x0, y0, x1, y1, sc in boxes:  # draw candidate boxes in white
            for x in range(max(0, x0), min(w, x1 + 1)):
                for y in (y0, y1):
                    if 0 <= y < hgt: img[y * w + x] = 255
            for y in range(max(0, y0), min(hgt, y1 + 1)):
                for x in (x0, x1):
                    if 0 <= x < w: img[y * w + x] = 255
        out = f"{sys.argv[2]}_{n}.pgm"
        open(out, 'wb').write(f"P5 {w} {hgt} 255\n".encode() + bytes(img))
        print(out, w, hgt, "candidates:", [b[4] for b in boxes]); n += 1
    i += 1
