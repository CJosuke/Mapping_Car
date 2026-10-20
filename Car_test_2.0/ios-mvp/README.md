# iOS MVP Controller (BLE)

This folder contains an MVP iPhone app that controls the car over BLE while your ESP32 can still keep Classic BluetoothSerial enabled.

## Transport design

- Existing: Classic Bluetooth SPP (`Car_Test_2_0`) for Android/serial tools.
- New: BLE Nordic UART style service (`Car_Test_2_0_BLE`) for iPhone.
- Both run at the same time on ESP32 firmware.

## BLE UUIDs

- Service: `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`
- RX (phone writes): `6E400002-B5A3-F393-E0A9-E50E24DCCA9E`
- TX (ESP notifies): `6E400003-B5A3-F393-E0A9-E50E24DCCA9E`

## Command protocol

- Motion hold commands: `W`, `A`, `S`, `D`
- Stop: `X`
- Speed: `1`, `2`, `3`
- Face select (line command): `FACE-"animation_id"\n`

## Build in Xcode

1. Open `CarControlMVP.xcodeproj` in Xcode.
2. Select an iPhone target (BLE does not work in simulator).
3. Build and run.
4. Tap Connect, then use controls.

## Notes

- MVP UI is intentionally simple and focused on proving end-to-end control.
- The app writes one-byte commands for movement/speed and line commands for FACE.
