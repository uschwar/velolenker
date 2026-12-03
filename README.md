# velolenker

Steers the bike – an ESP32-CAM detects the rider's head turn and sends arrow keys via Bluetooth (BLE keyboard) to the PC.

```text
      ESP32-CAM
  . . . [o]  - - - - watches the head turn - - - - >   ,-.
  :  .---+----------.                                 (   )   head turns left / right
  :  |              |                                __`-'
  :  |  <-  sim  -> |                           .---'  |
  :  |              |                           |      |`--.
  :  '-------+------'                         __|__ ___|____\__
  :          |                               /  |  \   o    /  \
  v          |                               \__o__/  ' `   \__o__/
 .-----------+------.                                       /_____\
 |  PC / controller |                                    smart trainer
 '------------------'                                    (e.g. KICKR)

  : . .  Bluetooth (BLE keyboard): left arrow / right arrow
  |      video: the PC shows the simulation on the screen
```

Details: [Spec](Spec%20ESP32-CAM%20Kopfsteuerung%20per%20Bluetooth.md) (in German)

## Build

```sh
pip install platformio          # or use a venv
pio run -e esp32cam             # build the firmware
pio run -e esp32cam -t upload   # flash via ESP32-CAM-MB
pio device monitor              # serial, 115200 baud
pio test -e native              # logic tests on the host
```

## Serial debug (115200 baud)

One CSV line per frame: `t_ms,fps,face,face_w,yaw_raw,yaw_s,state,ble`.
Lines starting with `#` are messages (calibration, heap/PSRAM, detection time and image brightness every 10 s).

Commands: `c` recalibrate · `t` test mode · `m` output mode · `f` dump frame · `?` help

After start-up, look straight ahead for 2 s (LED blinks fast) – this is the calibration.
If turning your head to the left makes `yaw_s` positive instead of negative, toggle `INVERT_YAW` or `CAM_HMIRROR` in `include/config.h`.

`f` dumps a frame (160×120 greyscale) as hex – useful for aiming the camera:

```sh
python tools/serial_capture.py /dev/ttyUSB1 12 f@5 > log.txt
python tools/frame2pgm.py log.txt frame      # -> frame_0.pgm
```
