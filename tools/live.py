# Live view of the head-pose debug output; also saves the raw serial log.
# usage: live.py [PORT] [LOGFILE]     keys: c/t/m/f + Enter are sent to the board, Ctrl+C quits
# f shows the current camera image as ASCII art (detector candidates drawn with O).
import sys, threading, time
import serial

port = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyUSB1"
logpath = sys.argv[2] if len(sys.argv) > 2 else "live.log"

s = serial.Serial(port, 115200, timeout=0.2)
s.dtr = False; s.rts = True; time.sleep(0.1); s.rts = False  # reset into the app

def keys():
    for line in sys.stdin:
        s.write(line.strip().encode())

threading.Thread(target=keys, daemon=True).start()

RAMP = " .:-=+*#%@"

def show_frame(rows, boxes, w):
    # 160x120 greyscale -> 80x30 ASCII, candidate boxes drawn with 'O'
    h = len(rows)
    out = []
    for ty in range(0, h - 3, 4):
        line = []
        for tx in range(0, w - 1, 2):
            ch = None
            for x0, y0, x1, y1 in boxes:
                if (y0 <= ty + 2 <= y1 and (abs(tx - x0) <= 1 or abs(tx - x1) <= 1)) or \
                   (x0 <= tx <= x1 and (abs(ty - y0) <= 2 or abs(ty - y1) <= 2)):
                    ch = "O"
            if ch is None:
                v = (rows[ty][tx] + rows[ty][tx + 1] + rows[ty + 2][tx] + rows[ty + 2][tx + 1]) // 4
                ch = RAMP[v * len(RAMP) // 256]
            line.append(ch)
        out.append("".join(line))
    print("\r" + " " * 100 + "\r" + "\n".join(out))

W = 41  # width of the yaw bar, covers -1..+1

def bar(y):
    pos = max(0, min(W - 1, int(round((y + 1) / 2 * (W - 1)))))
    cells = ["-"] * W
    for th in (-0.25, 0.25):
        cells[int(round((th + 1) / 2 * (W - 1)))] = "|"
    cells[W // 2] = "+"
    cells[pos] = "#"
    return "".join(cells)

frame = None  # (w, rows, boxes) while a #FRAME dump is being received
print(f"logging to {logpath}  |  yaw bar: left .. + .. right, '|' = enter threshold 0.25")
with open(logpath, "w") as log:
    try:
        while True:
            raw = s.readline()
            if not raw:
                continue
            line = raw.decode(errors="replace").rstrip()
            log.write(line + "\n"); log.flush()
            if line.startswith("#FRAME"):
                frame = (int(line.split()[1]), [], [])
                continue
            if frame is not None:
                fw_, rows, boxes = frame
                if line.startswith("#END"):
                    show_frame(rows, boxes, fw_)
                    frame = None
                elif line.startswith("#CAND"):
                    boxes.append(tuple(int(v) // 2 for v in line.split()[1:5]))
                elif len(line) == 2 * fw_:
                    rows.append(bytes.fromhex(line))
                continue
            if line.startswith("#") or not line[:1].isdigit():
                print("\r" + " " * 100 + "\r" + line)
                continue
            try:
                f = line.split(",")
                t, fps, face, fw, yr, ys, state, ble = f[:8]
                diag = f"  cand={f[8]} res={f[9]} w_any={f[10]}" if len(f) >= 11 else ""
                ys = float(ys)
            except ValueError:
                continue
            face_txt = f"FACE w={int(fw):3d}" if face == "1" else "no face   "
            sys.stdout.write(f"\r{float(fps):5.1f} fps  {face_txt}  yaw_s={ys:+.2f}  [{bar(ys)}]  {state:<7}{diag}")
            sys.stdout.flush()
    except KeyboardInterrupt:
        print()
