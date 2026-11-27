# Evaluate a guided_test.py log: per step, share of frames in the expected state
# (after a 1 s settle time), reaction time and false triggers while looking straight.
# usage: eval_guided.py LOGFILE
import sys

SETTLE_MS = 1000
steps, frames = [], []
for line in open(sys.argv[1]):
    line = line.strip()
    if line.startswith("#STEP"):
        _, name, t = line.split()
        steps.append((name, int(t)))
    elif line[:1].isdigit():
        f = line.split(",")
        if len(f) >= 8:
            frames.append((int(f[0]), f[2] == "1", float(f[4]), float(f[5]), f[6], float(f[1])))

print(f"{'step':<10}{'frames':>7}{'face%':>7}{'hit%':>7}{'react ms':>10}{'yaw_s range':>16}")
false_trig = 0
for (name, t0), (_, t1) in zip(steps, steps[1:]):
    if name == "CALIBRATE":
        continue
    fr = [f for f in frames if t0 <= f[0] < t1]
    settled = [f for f in fr if f[0] >= t0 + SETTLE_MS]
    hit = sum(1 for f in settled if f[4] == name)
    react = next((f[0] - t0 for f in fr if f[4] == name), None)
    ys = [f[3] for f in fr if f[1]]
    face = sum(1 for f in fr if f[1])
    if name == "NEUTRAL":
        false_trig += sum(1 for f in settled if f[4] != "NEUTRAL")
    rng = f"{min(ys):+.2f}..{max(ys):+.2f}" if ys else "-"
    print(f"{name:<10}{len(fr):>7}{100 * face / max(1, len(fr)):>6.0f}%{100 * hit / max(1, len(settled)):>6.0f}%"
          f"{(str(react) if react is not None else '-'):>10}{rng:>16}")
fps = [f[5] for f in frames]
print(f"\nfalse triggers while straight (settled frames): {false_trig}")
if fps:
    print(f"fps: min {min(fps):.1f}  avg {sum(fps) / len(fps):.1f}  max {max(fps):.1f}")
