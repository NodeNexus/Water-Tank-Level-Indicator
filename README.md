# Tank level controller

Keeps a tank filled on its own, with a float switch as a second opinion before anything overflows.

**[Try it in your browser](https://nodenexus.github.io/Water-Tank-Level-Indicator/)**

[![Tank level controller, shown in its browser demo](https://nodenexus.github.io/Water-Tank-Level-Indicator/preview.png)](https://nodenexus.github.io/Water-Tank-Level-Indicator/)

## What it does

- Starts the pump at 20% and stops it at 95%.
- Stops at once when the float switch says full, whatever the ultrasonic sensor thinks.
- Stops after 20 minutes without filling, and stays off until someone has looked at it.
- Has a manual mode in which all the safety stops still work.

## Parts

- ESP32 dev board
- HC-SR04 ultrasonic sensor
- 1 kΩ and 2 kΩ resistor
- Float switch
- Relay board and pump

## Wiring

| Part | Pin | Board | Note |
|---|---|---|---|
| HC-SR04 | TRIG | GPIO5 |  |
| HC-SR04 | ECHO | GPIO18 | through a 1 kΩ / 2 kΩ divider, the sensor answers at 5 V |
| Float switch | one wire | GPIO19 | the other wire to GND, closed when the tank is full |
| Pump relay | IN | GPIO27 |  |

HC-SR04 and relay to 5 V, all grounds together.

## Build it

1. Measure from the sensor to the water, empty and full, and set `EMPTY_CM` and `FULL_CM`.
2. Next to `WaterTankLevelIndicator.ino`, copy `secrets.example.h` to `secrets.h` and put your Wi-Fi name and password in it. Git ignores that file.
3. Open `WaterTankLevelIndicator.ino` in the Arduino IDE, choose the board **ESP32 Dev Module** and upload.
4. Open the Serial Monitor at 115200 baud. It prints the address to open on your phone.

Libraries, from the Arduino Library Manager: ArduinoJson 7.4.3.

## Settings

At the top of `WaterTankLevelIndicator.ino`:

| Setting | Default | What it does |
|---|---|---|
| `EMPTY_CM`, `FULL_CM` | 95, 10 | Sensor to water, empty and full. |
| `START_PCT`, `STOP_PCT` | 20, 95 | Levels that start and stop the pump. |
| `MAX_RUN_MS` | 20 min | Set this a little longer than a normal fill. |

## Tested

The sketch compiles for the **ESP32 Dev Module** (esp32:esp32 4.0.0), and GitHub compiles it again on every push. The code was rewritten in December 2026 and has not run on a real board since. Check the wiring and try it without a load first.

## Good to know

- The relay output is active high.
- Without a float switch, leave GPIO19 unconnected. The pump then relies on the ultrasonic sensor and the timer.

## Licence

[MIT](LICENSE)
