# Reset the board via RTS and print serial output for N seconds, optionally sending
# single-char commands at given times.
# usage: serial_capture.py PORT SECONDS [CMD@SEC ...]   e.g. f@6 c@8
import serial, sys, time
port, secs = sys.argv[1], float(sys.argv[2])
cmds = sorted((float(a.split('@')[1]), a.split('@')[0]) for a in sys.argv[3:])
s = serial.Serial(port, 115200, timeout=0.2)
s.dtr = False; s.rts = True; time.sleep(0.1); s.rts = False
t0 = time.time()
while time.time() - t0 < secs:
    while cmds and time.time() - t0 >= cmds[0][0]:
        s.write(cmds.pop(0)[1].encode())
    line = s.readline()
    if line: sys.stdout.write(line.decode(errors='replace'))
