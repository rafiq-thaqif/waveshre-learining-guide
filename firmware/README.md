# Firmware packages

The Waveshare Learning Guide distributes precompiled ESP32-S3 firmware through browser-based installers. The firmware packages target the ESP32-S3-POE-ETH-8DI-8DO. Arduino IDE and a separate filesystem uploader are not required by learners.

## Available packages

| Package | Purpose | Flash image | Build workflow |
| --- | --- | --- | --- |
| [Factory test](factory-test/README.md) | Official manufacturer firmware used for the Wi-Fi Access Point demonstration | `factory-test/ESP32-S3-POE-ETH-8DI-8DO.bin` | Supplied official binary |
| [Wi-Fi Station](sta/README.md) | Join an existing 2.4 GHz network and discover the assigned IP over USB | `sta/sta-firmware-merged.bin` | Build Wi-Fi STA firmware |
| [Custom Dashboard](dashboard/README.md) | Toolkit monitoring, Logic Rules, Ethernet-first onboarding, Wi-Fi and MQTT | `dashboard/dashboard-network-merged.bin` | Build Company Dashboard firmware |
| Legacy MQTT | Earlier standalone MQTT example, retained for reference | `mqtt/mqtt-aedes-v2-merged.bin` | Build MQTT firmware |

The active MQTT & Node-RED lesson uses the Custom Dashboard, not the standalone MQTT firmware. See [Node-RED instructions](../node-red/README.md). The legacy folder and workflow are still present; do not remove them without reviewing remaining legacy references in `app.js`.

## Installation and configuration

Each package includes a `manifest.json` for ESP Web Tools. The supplied images are flashed at offset `0x0`. The three custom images are 16 MiB merged binaries. Use desktop Chrome or Edge on the HTTPS learning guide with a USB-C data cable. Close other applications using the serial port before installation.

For the Custom Dashboard, install the image, provision a unique login over USB, then use a direct isolated Ethernet connection to open `http://192.168.4.178`. Wi-Fi is configured inside Network Config. Both laptop and board must be on the same reachable local Wi-Fi network for wireless access. The temporary Ethernet DHCP helper is intended for one directly connected laptop only, never a shared network.

The generic STA firmware instead receives Wi-Fi credentials over USB. The factory-test and STA lessons are not required before installing the Custom Dashboard. Flashing replaces the current firmware; back up settings, disconnect external loads and use full erase for a clean installation when appropriate.

## Developer build process

The GitHub Actions workflows install Arduino CLI and the required build dependencies. The Custom Dashboard workflow uses Espressif Arduino-ESP32 core 3.0.2, a 16 MiB flash configuration with OPI PSRAM, the supplied custom partition layout and the `embed_assets.py` script to embed the dashboard files. On initial boot the firmware installs those assets into LittleFS. The workflow compiles, checks the merged image size, records its SHA-256 checksum and publishes the image and build-status metadata.

- Keep each active `manifest.json`, image and `build-status.json` consistent. Do not manually set `ready` to `true` or remove compatibility checks.
- After modifying the dashboard source or `data/` assets, rebuild and reflash before testing the changes on hardware.
- Review GitHub Pages or Cloudflare deployment separately from the firmware build.
- Test changes on the target board with safe loads before distributing them. Build success is not a substitute for hardware testing.

See the individual package notes for configuration details. Do not store real credentials or service tokens in source files or public build artifacts.
