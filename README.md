# velolenker

Lenkt das Velo – ESP32-CAM erkennt die Kopfdrehung und sendet Pfeiltasten per Bluetooth (BLE-Tastatur) an den PC.

Details: [Spec](Spec%20ESP32-CAM%20Kopfsteuerung%20per%20Bluetooth.md)

## Build

```sh
pip install platformio          # oder venv
pio run -e esp32cam             # Firmware bauen
pio run -e esp32cam -t upload   # Flashen über ESP32-CAM-MB
pio device monitor              # Serial, 115200 Baud
pio test -e native              # Logik-Tests auf dem Host
```

## Serial-Debug (115200 Baud)

Pro Frame eine CSV-Zeile: `t_ms,fps,face,face_w,yaw_raw,yaw_s,state,ble`.
Zeilen mit `#` sind Meldungen (Kalibrierung, Heap/PSRAM, Erkennungszeit und Bildhelligkeit alle 10 s).

Befehle: `c` neu kalibrieren · `t` Testmodus · `m` Ausgabemodus · `f` Bild ausgeben · `?` Hilfe

Nach dem Start 2 s geradeaus schauen (LED blinkt schnell) – das ist die Kalibrierung.
Zeigt Kopf nach links `yaw_s` positiv statt negativ, `INVERT_YAW` oder `CAM_HMIRROR` in `include/config.h` umstellen.

`f` gibt ein Bild (160×120 Graustufen) als Hex aus – zum Ausrichten der Kamera:

```sh
python tools/serial_capture.py /dev/ttyUSB1 12 f@5 > log.txt
python tools/frame2pgm.py log.txt frame      # -> frame_0.pgm
```
