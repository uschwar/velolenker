# Spec: ESP32-CAM Kopfsteuerung per Bluetooth

Nov 27, 2026

## Ziel und Funktionsumfang

Ein ESP32-CAM erkennt das Gesicht des Nutzers, schätzt die Kopfdrehung (links/rechts) und sendet passende Tastendrücke per Bluetooth Low Energy (BLE) als HID-Tastatur an einen PC. So lässt sich eine Simulation mit Kopfbewegungen steuern, ohne Zusatzsoftware auf dem PC.

**Muss:**

- Kopf deutlich nach links gedreht → Taste LINKS (Default: Pfeil links).
- Kopf deutlich nach rechts gedreht → Taste RECHTS (Default: Pfeil rechts).
- Kopf geradeaus oder kein Gesicht → keine Taste.
- Alles läuft auf dem ESP32, kein PC-Programm nötig. Der PC koppelt das Gerät wie eine normale Bluetooth-Tastatur.

**Nicht im Umfang:** Neigung (hoch/runter), stufenlose Analogsteuerung, Gesichtswiedererkennung (wer), WLAN-Betrieb im Normalmodus.

## Hardware

Vorhanden ist ein ESP32-CAM (AI-Thinker-Layout) mit OV2640-Kamera auf einer ESP32-CAM-MB-Programmierplatine (Micro-USB, Tasten IO0 und RST). Pins sind für das AI-Thinker-Modell zu konfigurieren (`CAMERA_MODEL_AI_THINKER`).

| Teil | Detail | Hinweis |
| --- | --- | --- |
| SoC | ESP32 (Xtensa Dual-Core, 240 MHz) | Bluetooth Classic + BLE, kein S3 |
| PSRAM | 4 MB | Muss aktiviert sein, Framebuffer liegt dort |
| Kamera | OV2640 | Schutzfolie vom Objektiv entfernen |
| Blitz-LED | GPIO 4 | Im Betrieb aus lassen (blendet, zieht Strom) |
| Rote Status-LED | GPIO 33, aktiv LOW | Für Statusanzeige nutzen |
| Flashen | über ESP32-CAM-MB, USB | IO0 halten + RST für Download-Modus, falls Auto-Reset nicht greift |
| Stromversorgung | 5 V über USB | Stabiles Netzteil, Kamera + Funk ziehen Spitzenströme |

Montage: Kamera frontal vor dem Nutzer (z. B. auf dem Monitor), Abstand ca. 40–80 cm. Das Bild ist ggf. zu spiegeln oder zu drehen (`set_hmirror`, `set_vflip`), damit "links" aus Sicht des Nutzers stimmt.

## Software-Stack und Toolchain

Empfohlen: PlatformIO mit Arduino-Framework auf **Arduino-ESP32 Core 2.0.x**. Dieser Core enthält noch die ESP-DL-Gesichtserkennung (`human_face_detect_msr01.hpp`, `human_face_detect_mnp01.hpp`), die im CameraWebServer-Beispiel genutzt wird. In Core 3.x wurde sie aus dem Beispiel entfernt.

| Baustein | Wahl | Zweck |
| --- | --- | --- |
| Build | PlatformIO, Board `esp32cam` | Reproduzierbare Versionen über `platformio.ini` |
| Kamera | `esp_camera` (im Core enthalten) | OV2640 ansteuern |
| Gesichtserkennung | ESP-DL zweistufig: MSR01 + MNP01 | Gesichtsrahmen + 5 Landmarken |
| Bluetooth-Tastatur | `ESP32-BLE-Keyboard` (T-vK) im NimBLE-Modus (`USE_NIMBLE`) + `NimBLE-Arduino` | BLE-HID, weniger RAM als Bluedroid |

Vorgaben an den Agenten:

- Versionen in `platformio.ini` fest pinnen und vorher prüfen, dass die gewählte Plattform-Version wirklich Core 2.0.x mit den ESP-DL-Headern liefert.
- Falls die Header fehlen: auf ESP-IDF + eine ältere ESP-WHO-Version mit ESP32-Unterstützung ausweichen (neuere ESP-WHO-Versionen zielen auf ESP32-S3/P4).
- PSRAM aktivieren (`-DBOARD_HAS_PSRAM`, `-mfix-esp32-psram-cache-issue`), Partition mit genügend App-Speicher wählen (z. B. `huge_app.csv`).
- WLAN nicht initialisieren. Classic-BT-Speicher freigeben (`esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT)`), falls nicht automatisch geschehen.

## Architektur und Ablauf

Eine Hauptschleife verarbeitet Bild für Bild; das Ergebnis steuert eine Zustandsmaschine, die allein die Tasten drückt und loslässt.

1. Kamerabild holen (`esp_camera_fb_get`).
2. Gesicht und Landmarken erkennen, Framebuffer sofort zurückgeben.
3. yaw berechnen, glätten.
4. Zustandsmaschine aktualisieren (siehe Bild).
5. Bei Zustandswechsel BLE-Tasten senden/loslassen.
6. Debug-Zeile ausgeben, LED setzen.

Kamera und Erkennung laufen als FreeRTOS-Task auf Core 1; der BLE-Stack bleibt auf Core 0.

| Datei | Inhalt |
| --- | --- |
| `config.h` | Alle Parameter (siehe Konfiguration) |
| `camera.cpp/.h` | Kamera-Init mit AI-Thinker-Pins, Bild holen |
| `face.cpp/.h` | ESP-DL-Aufruf, grösstes Gesicht, Landmarken |
| `headpose.cpp/.h` | yaw, Glättung, Kalibrierung, Zustandsmaschine; ohne Hardware-Abhängigkeit, testbar |
| `ble_output.cpp/.h` | BLE-Tastatur, HOLD/TAP/TAP\_REPEAT, releaseAll (noch nicht umgesetzt) |
| `status.cpp/.h` | LED-Muster, Serial-Ausgabe und -Befehle |
| `main.cpp` | Setup und Hauptschleife |

```mermaid
stateDiagram-v2
    [*] --> NEUTRAL
    NEUTRAL --> LINKS: yaw_s < -ENTER_TH
    LINKS --> NEUTRAL: yaw_s > -EXIT_TH
    NEUTRAL --> RECHTS: yaw_s > ENTER_TH
    RECHTS --> NEUTRAL: yaw_s < EXIT_TH
    LINKS --> RECHTS: yaw_s > ENTER_TH
    RECHTS --> LINKS: yaw_s < -ENTER_TH
```

In NEUTRAL wird nichts gedrückt; nur eine deutliche Drehung führt nach LINKS oder RECHTS, und erst eine klare Rückdrehung zurück.

## Algorithmus Kopfdrehung

Die Drehung wird aus der Lage der Nase relativ zur Augenmitte geschätzt. Frontal liegt die Nase mittig zwischen den Augen; dreht sich der Kopf, wandert sie zur Seite.

1. **Bild holen:** `PIXFORMAT_RGB565`, Start mit `FRAMESIZE_QVGA` (320×240). Danach kleinere Auflösung testen, falls zu langsam.
2. **Gesicht finden:** MSR01 → Kandidaten, MNP01 → verfeinerter Rahmen + 5 Landmarken. Startparameter wie im CameraWebServer-Beispiel. Bei mehreren Gesichtern das grösste nehmen; Gesichter unter `MIN_FACE_WIDTH` ignorieren.
3. **Landmarken lesen:** linkes Auge, rechtes Auge, Nase. Die Reihenfolge im Keypoint-Array im Header/Beispiel prüfen, nicht raten.
4. **Rohwert berechnen** (normiert, unabhängig vom Abstand zur Kamera):

```latex
yaw = \frac{x_{Nase} - \frac{x_{AugeL} + x_{AugeR}}{2}}{|x_{AugeR} - x_{AugeL}|} - yaw_{0}
```

`yaw_0` ist der Kalibrierwert für "geradeaus". Das Vorzeichen hängt von Spiegelung/Montage ab und ist über `INVERT_YAW` umschaltbar.

5. **Glätten:** exponentieller Mittelwert, `yaw_s = α × yaw + (1 − α) × yaw_s`.
6. **Hysterese:** Zustand LINKS betreten bei `yaw_s < −ENTER_TH`, verlassen bei `yaw_s > −EXIT_TH`. RECHTS spiegelbildlich. `EXIT_TH < ENTER_TH`, damit es an der Schwelle nicht flattert.
7. **Entprellen:** Zustandswechsel erst nach `CONFIRM_FRAMES` aufeinanderfolgenden Frames.
8. **Gesicht verloren:** Bei starker Drehung (ab ca. 45°) verliert der Detektor das Gesicht oft. Dann den letzten Zustand noch `LOST_HOLD_MS` halten, danach auf NEUTRAL gehen und alle Tasten loslassen.

**Kalibrierung:** Beim Start 2 s lang `yaw` mitteln, während der Nutzer geradeaus schaut → `yaw_0`. Neu kalibrieren per Serial-Befehl `c` oder langem Druck auf die IO0-Taste (nur falls GPIO 0 nach dem Boot sicher lesbar ist).

## Bluetooth-Ausgabe

Das Gerät meldet sich als BLE-Tastatur mit dem Namen `HeadControl` und wird am PC wie jede Bluetooth-Tastatur gekoppelt (Just Works, ohne PIN).

| Modus | Verhalten | Wann sinnvoll |
| --- | --- | --- |
| `HOLD` (Default) | Taste gedrückt halten, solange der Zustand LINKS/RECHTS gilt; bei NEUTRAL loslassen | Umschauen oder Lenken, solange der Kopf gedreht ist |
| `TAP` | Einmal kurz drücken beim Eintritt in LINKS/RECHTS (Dauer `TAP_MS`) | Einzelbefehle, z. B. Ansicht umschalten |
| `TAP_REPEAT` | Wie `TAP`, aber alle `REPEAT_MS` erneut, solange der Zustand gilt | Schrittweises Drehen |

Regeln:

- Nie beide Tasten gleichzeitig gedrückt; beim Wechsel LINKS → RECHTS erst loslassen.
- Bei Verbindungsabbruch, Gesichtsverlust nach `LOST_HOLD_MS` oder Reset: `releaseAll()`.
- Nach Trennung automatisch wieder werben (Advertising), damit der PC neu verbinden kann.
- Tasten sind konfigurierbar (Pfeiltasten, A/D, Q/E …).

## Konfiguration

Alle Parameter stehen gesammelt in `config.h`. Die Startwerte sind Schätzungen und werden beim Testen angepasst.

| Parameter | Default | Bedeutung |
| --- | --- | --- |
| `KEY_LEFT` / `KEY_RIGHT` | `KEY_LEFT_ARROW` / `KEY_RIGHT_ARROW` | Gesendete Tasten |
| `OUTPUT_MODE` | `HOLD` | `HOLD`, `TAP` oder `TAP_REPEAT` |
| `TAP_MS` | 50 ms | Dauer eines Tastendrucks im TAP-Modus |
| `REPEAT_MS` | 250 ms | Wiederholintervall im TAP\_REPEAT-Modus |
| `ENTER_TH` | 0.25 | Schwelle für Eintritt in LINKS/RECHTS (normierter yaw) |
| `EXIT_TH` | 0.15 | Schwelle für Rückkehr zu NEUTRAL |
| `EMA_ALPHA` | 0.5 | Glättung, höher = schneller, unruhiger |
| `CONFIRM_FRAMES` | 2 | Frames bis zum Zustandswechsel |
| `LOST_HOLD_MS` | 400 ms | Zustand halten nach Gesichtsverlust |
| `MIN_FACE_WIDTH` | 50 px | Kleinere Gesichter ignorieren |
| `INVERT_YAW` | true | Links/rechts vertauschen (true: ungespiegeltes Kamerabild) |
| `CAL_MS` | 2000 ms | Dauer der Startkalibrierung |
| `FRAME_SIZE` | `FRAMESIZE_QVGA` | Kameraauflösung |
| `BLE_NAME` | `HeadControl` | Gerätename beim Koppeln |
| `DEBUG_SERIAL` | true | Messwerte über Serial ausgeben |

## Debug, Kalibrierung und Statusanzeige

**Serial (115200 Baud)**, pro Frame eine Zeile, gut zum Plotten:

```
t_ms,fps,face,face_w,yaw_raw,yaw_s,state,ble
```

Befehle über Serial:

- `c`: neu kalibrieren (yaw\_0)
- `t`: Testmodus an/aus (Zustände berechnen, aber keine Tasten senden)
- `m`: Ausgabemodus durchschalten (HOLD → TAP → TAP\_REPEAT)

**Rote LED (GPIO 33, aktiv LOW):**

| Muster | Bedeutung |
| --- | --- |
| Langsam blinkend | Nicht verbunden, wirbt per BLE |
| Aus | Verbunden, kein Gesicht |
| Dauerhaft an | Verbunden, Gesicht erkannt |
| Schnell blinkend | Kalibrierung läuft |

Optional (nur Debug-Build, nicht im Normalbetrieb): ein Build-Flag `DEBUG_WIFI_STREAM`, das wie CameraWebServer einen MJPEG-Stream mit eingezeichneten Landmarken liefert. Damit lässt sich die Kameraposition einrichten. BLE ist in diesem Modus aus, um RAM zu sparen.

## Abnahmekriterien und Tests

Fertig ist das Projekt, wenn alle Punkte unten auf der echten Hardware erfüllt sind.

- [ ] Kompiliert reproduzierbar mit `pio run`, Flashen über die ESP32-CAM-MB klappt.
- [ ] Kamera und Gesichtserkennung laufen, Serial zeigt fps und yaw-Werte. Ziel: mindestens 4 fps bei QVGA (tatsächlichen Wert messen und dokumentieren).
- [ ] Freier Heap und PSRAM werden beim Start und alle 10 s geloggt, kein stetiger Abfall über 30 min.
- [ ] Windows 10/11 koppelt `HeadControl` als Tastatur; im Editor erscheinen beim Kopfdrehen die richtigen Pfeiltasten-Wirkungen.
- [ ] Geradeaus schauen löst über 60 s keine einzige Taste aus.
- [ ] Drehung um ca. 30° löst die richtige Seite in mindestens 9 von 10 Versuchen aus, Reaktionszeit unter 500 ms.
- [ ] Gesicht verlässt das Bild → spätestens nach `LOST_HOLD_MS` sind alle Tasten losgelassen.
- [ ] Bluetooth trennen und wieder verbinden funktioniert ohne Neustart; keine hängenden Tasten.
- [ ] Testmodus `t` sendet nachweislich nichts.

Reine Logik (yaw-Formel, Glättung, Hysterese, Zustandsmaschine) in eine eigene Datei ohne Hardware-Abhängigkeiten auslagern und mit `pio test -e native` gegen Beispielwerte testen.

## Risiken, Fallbacks und offene Punkte

| Risiko | Folge | Fallback |
| --- | --- | --- |
| Zu wenig RAM für Kamera + ESP-DL + BLE | Absturz oder Init-Fehler | NimBLE statt Bluedroid, kleinere Auflösung, `fb_count = 1`, WLAN aus |
| Zu langsam (unter ca. 3 fps) | Träge Reaktion | Kleinere Auflösung, nur MSR01 + Landmarken aus MNP01 seltener, CPU auf 240 MHz |
| Landmarken zu ungenau | Falsche Seite, Flattern | Schwellen erhöhen; alternativ Gesichtsmitte im Bild statt Nase nutzen (misst dann Verschiebung, nicht Drehung) |
| ESP-DL-Header nicht im gewählten Core | Baut nicht | ESP-IDF + ältere ESP-WHO-Version |
| Schlechtes Licht, Gegenlicht | Gesicht wird nicht erkannt | Licht von vorn; Belichtung/Gain der OV2640 anpassen |

Wenn der ESP32 grundsätzlich nicht reicht: gleiche Software-Idee auf einem ESP32-S3-Kamerabörd (z. B. XIAO ESP32S3 Sense), dort mit aktuellem ESP-WHO. Die Logik- und BLE-Teile sollen dafür portierbar bleiben.

**Offene Punkte** (vor oder während der Umsetzung klären):

- Welche Simulation und welche Tasten erwartet sie? Default sind die Pfeiltasten.
- Halten oder einmal drücken? Default ist `HOLD`.
- Betriebssystem des PCs? Annahme: Windows 10/11.
