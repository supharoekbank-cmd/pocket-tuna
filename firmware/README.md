# Pocket Tuna firmware (ESP32-S3-Touch-AMOLED-1.8, V2)

Arduino sketch: `pocket_tuna_fw.ino` + `pin_config.h` (+ generated `assets.h`, not committed: RGB565 background 360x426 and bear sprites 80x69, transparent key 0xF81F).

Build: esp32 core 3.2.0, board `esp32s3` (PSRAM=OPI, Flash 16MB, USB CDC on boot), libraries from waveshareteam/ESP32-S3-Touch-AMOLED-1.8 `examples/arduino-v2/libraries` (GFX Library for Arduino 1.6.4, Arduino_DriveBus, Adafruit_XCA9554).

Install from the browser: https://supharoekbank-cmd.github.io/pocket-tuna/flash/
