# Waveshare Factory Test Firmware

This directory contains the official factory-test binary from the user-supplied `ESP32-S3-POE-ETH-8DI-8DO-Demo.zip`.

- Target: ESP32-S3
- Firmware file: `ESP32-S3-POE-ETH-8DI-8DO.bin`
- Official flash address: `0x00`
- File size: 1,831,584 bytes
- SHA-256: `05d12b182cc5e24c1b170b5e3918ea597c6776dbeff33e40e101cb9cfdfbc519`
- Source: Waveshare demo package, `Firmware/ESP32-S3-POE-ETH-8DI-8DO.bin`

The `manifest.json` is used by ESP Web Tools. It offers the factory-test image as one contiguous image at offset `0x00`, matching Waveshare's flashing instructions.

## Important

This is Waveshare's factory-test firmware. It is not the custom JSON serial bridge firmware used by the website's Local I/O USB monitor. It may replace the current program and restart the board. Put connected loads and machinery into a safe state before flashing. Do not disconnect USB or board power during flashing.

The manifest asks the installer to offer a full-flash erase choice. Erasing removes existing firmware and stored configuration. Review the prompt before proceeding.
