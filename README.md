# EmberPulse — ESP32-S3 Kitchen Hazard & Post-Exposure Vitals Handheld

![MCU](https://img.shields.io/badge/MCU-ESP32--S3%20N16R8-007ACC?style=flat-square)
![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v4.4.3-E7352C?style=flat-square)
![UI](https://img.shields.io/badge/UI-LVGL%20v8-2EA44F?style=flat-square)
![C++](https://img.shields.io/badge/C%2B%2B-C%2B%2B11-00599C?style=flat-square)
![Binary](https://img.shields.io/badge/Binary-507%20KB-2EA44F?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-yellow?style=flat-square)

An embedded C++11 multi-application handheld terminal built on ESP-IDF v4.4.3 and LVGL v8 for the ALIENTEK ATK-DNESP32S3 (`ESP32-S3 N16R8`, 16 MB Flash / 8 MB Octal PSRAM) with a 2.4" ST7789 320x240 TFT display.

EmberPulse unifies kitchen hazard detection and immediate post-exposure physiological self-assessment into a single safety loop: KitchenGuard continuously monitors smoke, toxic air, flame, climate/barometer, and 24 GHz mmWave presence/distance; whenever smoke or poor-air exposure is suspected, HeartRate provides instant MAX30102 SpO2 and heart-rate self-checks with a live PPG waveform.

## Hardware Showcase

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/kitchen_guard.jpg" alt="KitchenGuard Environmental & Hazard Monitor" width="100%" />
      <br />
      KitchenGuard — Climate, Barometer, Flame, Smoke, AQI &amp; 24 GHz mmWave Ranging
    </td>
    <td align="center" width="50%">
      <img src="docs/images/heart_rate.jpg" alt="HeartRate PPG & SpO2 Vitals" width="100%" />
      <br />
      HeartRate — MAX30102 Live PPG Waveform, BPM &amp; SpO2 Vitals
    </td>
  </tr>
</table>

---

## Applications & Capabilities

### 1. KitchenGuard — Environmental & Safety Monitor
- Climate & Barometer (`BMP280` + `DHT11`): Real-time ambient temperature, atmospheric pressure (hPa), and relative altitude tracking over `I2C0`, paired with a `DHT11` single-wire humidity interface.
- Gas & Flame Sensing (`MQ-2`, `MQ-135`, IR Flame):
  - Analog sampling for smoke (`ppm`), air quality (`AQI`), and infrared flame intensity (`%`).
  - Automatic clean-air baseline calibration (`R_clean`) with power-law response curves to eliminate cold-start false alarms, plus manual one-button zeroing (`KEY1`).
- 24 GHz mmWave Human Radar (`Rd-03` / `S3KM1110`):
  - Combines hardware presence detection (`OT2` on `IO48`) with a custom non-blocking `UART1` parser (`Rd03Radar`, `OT1` on `IO16`, `115200 bps`) supporting both ASCII (`Range <cm>`) and binary (`F4 F3 F2 F1`) report frames for live centimeter/meter distance readout.
- Tiered Alerting: Onboard buzzer (`XL9555 P0_3`) sounds on critical hazards (smoke `>= 300 ppm` or unattended flame `>= 3 s`), with a slower warning cadence on elevated AQI (`>= 180`). Supports instant audio mute (`BOOT` or `KEY0`) and optional external common-cathode RGB status LED (`IO13 / IO10 / IO8`).

### 2. HeartRate — Optical PPG & SpO2 Monitor
- High-SNR Optical Acquisition (`MAX30102`): Configured at 100 Hz sampling, 18-bit ADC resolution, 4x FIFO averaging, and 12.5 mA (`0x3F`) Red/IR LED drive over shared `I2C0` (`0x57`).
- Fast-Lock Signal Processing: Uses a bounded, fast-decay adaptive envelope (`s_env`) to suppress finger-placement DC transients and lock onto systolic peaks within 2–3 seconds, computing a 4-beat moving-average BPM, R-ratio SpO2 (`%`), and a live crimson PPG waveform.
- Clean Low-Power Exit: Automatically shuts down the MAX30102 LEDs when returning to the launcher.

---

## Engineering Highlights

- Modular Acyclic Architecture (`namespace emberpulse`): Clean 6-component ESP-IDF dependency DAG (`main` -> `apps` -> `{app_manager, sensors, display, keypad, board}`) with zero circular dependencies and centralized pin definitions in `board_pins.h`.
- RAII LVGL Thread Safety: Replaces error-prone preprocessor macros with a scoped `LvglLock` mutex guard and a 1 ms `esp_timer` LVGL tick callback.
- Dual-I2C Bus Isolation: External I2C sensors (`BMP280` + `MAX30102`) operate on `I2C0` (`IO15 / IO17`), isolated from the onboard `XL9555` I/O expander bus on `I2C1` (`IO41 / IO42`).
- Octal PSRAM Safety: Strictly avoids `IO35`, `IO36`, and `IO37` (internally bound to the 8 MB Octal PSRAM on `N16R8`), preventing bus contention and boot crashes.
- High-Contrast Dark UI & Custom Icons: `#000000` canvas, `#1C1C1E` elevated cards with `1px` `#2C2C2E` hairline borders, `24pt` Montserrat hero numerals, and custom 112x112 supersampled anti-aliased RGB565 squircle launcher icons (`kitchen_guard_icon.h` & `heart_rate_icon.h`).
- Instant Offline Boot (~1 s) & Lean Footprint: No blocking Wi-Fi STA init at boot (preventing MQ-heater + RF current-spike brownouts); compiled firmware is 507 KB (`0x7bb00` bytes, 88% free on a 4 MB app partition).

---

## Hardware Allocation Summary

For complete power rail instructions, module pinouts, and electrical safety rules, see [`HARDWARE_WIRING.txt`](HARDWARE_WIRING.txt).

| Module | Function | Interface | ESP32-S3 GPIO | Power |
| :--- | :--- | :--- | :--- | :--- |
| BMP280 | Temp / Pressure / Altitude | `I2C0` (`0x76`) | `IO15` (SDA), `IO17` (SCL) | 3.3 V |
| MAX30102 | Heart Rate / SpO2 / PPG | `I2C0` (`0x57`) | `IO15` (SDA), `IO17` (SCL) | 3.3 V |
| IR Flame | Flame Intensity (`AO`) | `ADC1_CH2` | `IO3` | 3.3 V |
| MQ-135 | Air Quality AQI (`AO`) | `ADC1_CH8` | `IO9` | 5 V |
| MQ-2 | Smoke Concentration (`AO`) | `ADC2_CH7` | `IO18` | 5 V |
| Rd-03 | 24 GHz Presence & Distance | `UART1_RX` + `GPIO` | `IO16` (`OT1`), `IO48` (`OT2`) | 3.3 V |
| DHT11 | Humidity (`I/O`) | Single-Wire | `IO14` | 3.3 V |
| RGB LED | Optional Status Indicator | `GPIO` Out | `IO13` (R), `IO10` (G), `IO8` (B) | 3.3 V |

---

## Controls

| Screen | Action | Input |
| :--- | :--- | :--- |
| Launcher | Switch app / Open app | `KEY2` (Left) / `KEY0` (Right) / Short-press `BOOT` or `KEY3` (Up) |
| KitchenGuard | Mute / Unmute buzzer | Short-press `BOOT` or `KEY0` |
| KitchenGuard | Recalibrate clean-air baseline | Press `KEY1` |
| KitchenGuard / HeartRate | Exit to launcher | Hold `BOOT` (~0.5 s) |

---

## Project Structure

```text
EmberPulse/
├── CMakeLists.txt                       # project(EmberPulse)
├── partitions.csv                       # 16 MB Flash / 4 MB app partition layout
├── sdkconfig                            # ESP32-S3 N16R8 Octal PSRAM & LVGL config
├── HARDWARE_WIRING.txt                  # Full hardware interface & wiring specification
├── LICENSE                              # MIT License
├── .clang-format                        # LLVM C++11 formatting rules
├── .gitattributes                       # Linguist rules for accurate C++ language stats
├── .gitignore                           # ESP-IDF build & temporary artifact exclusions
├── docs/
│   └── images/                          # Hardware photos (kitchen_guard.jpg, heart_rate.jpg)
├── main/
│   ├── CMakeLists.txt
│   └── main.cpp                         # NVS, board I/O init, AppManager & app registration
└── components/
    ├── board/
    │   ├── board_pins.h                 # Single source of truth for all GPIOs, I2C, UART & ADC
    │   └── board_io.{h,cpp}             # I2C0/I2C1 setup, XL9555 LCD reset, keypad & buzzer
    ├── display/
    │   └── display_driver.{h,cpp}       # 320x240 ST7789 LVGL port, tick timer & RAII LvglLock
    ├── keypad/
    │   └── keypad.{h,cpp}               # Debounced InputEvent polling (KEY0–KEY3 + BOOT)
    ├── sensors/
    │   ├── rd03_radar.{h,cpp}           # 24 GHz UART1 dual-protocol (ASCII + binary) parser
    │   ├── max30102.{h,cpp}             # Fast-lock Red/IR PPG driver (I2C0 0x57)
    │   └── kitchen_sensors.{h,cpp}      # BMP280, DHT11, Flame, MQ-2, MQ-135, Radar & RGB LED
    ├── app_manager/
    │   ├── app_interface.h              # Clean AppDescriptor lifecycle contract
    │   ├── app_manager.{h,cpp}          # App registry & active app state machine
    │   └── launcher_ui.{h,cpp}          # Centered LVGL launcher screen
    ├── apps/
    │   ├── kitchen_guard/               # kitchen_guard_app.{h,cpp} & kitchen_guard_icon.h
    │   └── heart_rate/                  # heart_rate_app.{h,cpp} & heart_rate_icon.h
    ├── lvgl/                            # LVGL v8 graphics library (vendored)
    └── lvgl_esp32_drivers/              # ST7789 SPI display driver (vendored)
```

---

## Build & Flash

Requires ESP-IDF v4.4.3 configured for `esp32s3`:

```powershell
idf.py set-target esp32s3
idf.py -p COM5 build flash
```

### Practical Notes
- Download Mode: If auto-reset does not enter bootloader mode when all sensors are attached, hold `BOOT`, tap `RESET`, release `BOOT`, then run `idf.py -p COM5 flash`.
- Gas Sensor Warm-Up: Allow 1–3 minutes after power-on for the MQ-2 and MQ-135 heaters to stabilize, then press `KEY1` inside `KitchenGuard` to zero the clean-air baseline.
- PPG Measurement: Rest a fingertip lightly on the `MAX30102` optical window without pressing down hard; waveform and vitals lock within 2–3 seconds.

---

## License

This project is licensed under the MIT License — see the [`LICENSE`](LICENSE) file for details.
