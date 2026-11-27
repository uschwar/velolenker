# Guided head-turn test: prompts the user step by step, shows the live state and
# writes the serial log with "#STEP <expected> <t_ms>" markers for later evaluation.
# usage: guided_test.py [PORT] [LOGFILE] [ROUNDS]
import sys, time
import serial

port = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyUSB1"
logpath = sys.argv[2] if len(sys.argv) > 2 else "guided.log"
rounds = int(sys.argv[3]) if len(sys.argv) > 3 else 3

STEP_S = 4
steps = [("CALIBRATE", "look STRAIGHT at the camera, keep still", 6)]
for _ in range(rounds):
    steps += [("NEUTRAL", "look STRAIGHT", STEP_S), ("LEFT", "turn your head to YOUR LEFT  <<<", STEP_S),
              ("NEUTRAL", "look STRAIGHT", STEP_S), ("RIGHT", "turn your head to YOUR RIGHT  >>>", STEP_S)]
steps += [("NEUTRAL", "look STRAIGHT", STEP_S)]

s = serial.Serial(port, 115200, timeout=0.05)
s.dtr = False; s.rts = True; time.sleep(0.1); s.rts = False

def board_ms_now(last_line_ms, last_line_wall):
    return None if last_line_ms is None else int(last_line_ms + (time.time() - last_line_wall) * 1000)

with open(logpath, "w") as log:
    # wait for the board to come up (first CSV line)
    last_ms = None; last_wall = time.time()
    print("waiting for board...")
    t_start = time.time()
    while last_ms is None and time.time() - t_start < 10:
        line = s.readline()
        if line:
            txt = line.decode(errors="replace").rstrip(); log.write(txt + "\n")
            if txt[:1].isdigit() and "," in txt:
                last_ms = int(txt.split(",")[0]); last_wall = time.time()
    if last_ms is None:
        sys.exit("no data from board")

    for i, (expected, text, dur) in enumerate(steps):
        log.write(f"#STEP {expected} {board_ms_now(last_ms, last_wall)}\n")
        print(f"\n=== {i + 1}/{len(steps)}: {text} ===")
        end = time.time() + dur
        state = face = "?"
        while time.time() < end:
            line = s.readline()
            if line:
                txt = line.decode(errors="replace").rstrip(); log.write(txt + "\n")
                f = txt.split(",")
                if txt[:1].isdigit() and len(f) >= 8:
                    last_ms = int(f[0]); last_wall = time.time()
                    state = f[6]; face = "face" if f[2] == "1" else "NO FACE"
            left = end - time.time()
            mark = "ok " if expected in ("CALIBRATE", state) else "   "
            sys.stdout.write(f"\r  {left:3.1f}s  state={state:<7} {mark} ({face})      ")
            sys.stdout.flush()
    log.write(f"#STEP END {board_ms_now(last_ms, last_wall)}\n")
print("\n\ndone - log written to", logpath)
