# Generic Wi-Fi STA firmware

This sketch is based on Waveshare's supplied `MAIN_WIFI_STA` example. The fixed SSID and password macros have been removed. A learner enters their own SSID and password in the public learning website; the browser sends them directly to the board over USB serial using a hex-encoded line protocol. The ESP32 stores them locally in Preferences/NVS. They are not compiled into this firmware and are not sent to a website backend.

## Serial protocol

- `STA_CONFIG|<ssid-hex>|<password-hex>`: validate, store the credentials in NVS, acknowledge, then restart.
- `STA_STATUS`: return a JSON `wifi_status` message with `connected`, `connecting`, or `not_configured`; on success it includes the DHCP IP and unique hostname.

The browser uses 115200 baud. It never logs or persists the Wi-Fi password. The password is stored in ESP32 NVS without application-level encryption; treat physical access to a configured board as access to its local network configuration.

## Build

The repository workflow `.github/workflows/build-wifi-sta.yml` compiles this sketch with Espressif Arduino-ESP32 core 3.0.2 and the supplied NTPClient library, then merges the bootloader, partition table, boot_app0 and application image into `sta-firmware-merged.bin` at offset `0x0`. The workflow commits the generated binary and marks `build-status.json` ready.

Target settings: ESP32S3 Dev Module, 16 MB flash, OPI PSRAM, QIO 80 MHz, 16 MB partition layout with 3 MB app / FATFS, Hardware CDC + CDC on boot.
