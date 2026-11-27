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
