# Beat Controller breadboard test

| Signal | ESP32-C3 SuperMini | BMI160 breakout |
| --- | --- | --- |
| Shared SCK | GPIO4 | SCL |
| Shared MOSI | GPIO3 | SDA |
| Shared MISO | GPIO5 | SAO/SDO on all three boards. Add these jumpers, which are missing from the drawing. |
| Top, pair 1 | GPIO7 | CS |
| Middle, pair 2 | GPIO8 | CS |
| Bottom, pair 3 | GPIO9 | CS |

Use a common GND and 3.3 V sensor logic. The drawing routes 5 V to BMI160 VIN. Use that route only if your exact BMI160 breakout documents a 5 V-capable VIN and 3.3 V logic. Power the magnetometers from a verified 3.3 V rail. On each pair, connect BMI160 SDX to magnetometer SDA and SCX to SCL. Use local 4.7 kΩ pull-ups to the 3.3 V I/O rail if absent from the breakouts. Keep the three auxiliary buses separate.

GPIO8 and GPIO9 are boot straps. Keep CS lines high at reset during normal startup. If CS has no pull-up on the breakout, add a 10 kΩ pull-up to 3.3 V. Unplug the GPIO8/9 CS jumpers while diagnosing a boot or flashing issue.

Run from an ESP-IDF terminal. The build directory below also avoids reusing an existing build cache from another machine.

```text
idf.py -B build-bench build
idf.py -B build-bench -p COMx flash monitor
```

Use the SuperMini USB serial port at 115200. Reset to see the startup probe logs. Each pair should report BMI160 ID `0xD1`, then its magnetometer model and I²C address. Pair 1 (GPIO7) uses HSCDTD008A at `0x0C` (ID `0x49`). Pairs 2 and 3 (GPIO8 and GPIO9) use QMC5883P at `0x2C` (ID `0x80`). The `mag_addr` array in `main/imu.c` sets the order. An ID mismatch stops initialization without probing other addresses.

Move one pair at a time and watch its `q=w,x,y,z` and `mag_uT=x,y,z` fields. `9DOF` indicates that a recent, plausible magnetic reading is being used for heading correction. `6DOF` means the quaternion is currently based on accel and gyro. The test reads the 20-byte BMI160 sensor block separately for each pair.

The per-pair calibration in `main/main.c` defaults to aligned axes, zero offsets, and unit scale. Set the signed axis mapping from the actual breakout mounting and fill in measured offsets and scales before interpreting absolute yaw.
