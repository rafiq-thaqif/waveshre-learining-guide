# Custom Dashboard v3.0 — Toolkit Edition

Original toolkit dashboard, including Digital I/O, Digital Output Logic Rules, DI trigger/on-time and process metrics, health, MQTT, RS485 Modbus RTU, SD card and Telegram, with v2.1 Ethernet-first onboarding and a new Network Config page. No PLC/Settimino dependency.

Build using GitHub Actions **Build Company Dashboard firmware**. The workflow generates `dashboard-v3-merged.bin` and `build-status.json`. Do not manually set ready. The manifest installs at offset 0 with the original 16 MiB configuration and embedded LittleFS assets. Arduino IDE and LittleFS uploader are not required by learners.

Flash with full erase for a clean upgrade (back up all settings first); provision a unique login over USB. Wi-Fi is optional. On an isolated direct Ethernet cable only, enable the temporary DHCP helper over USB. The board has fixed 192.168.4.178/23, the laptop can receive 192.168.4.176, and neither Ethernet gateway nor DNS is advertised. The helper stops after 15 minutes, link loss, reset or explicit disable. If automatic assignment fails, use manual IPv4 fallback from the learning guide. Do not enable on shared networks. Open the fixed address and use Network Config to join Wi-Fi; the Ethernet address remains fixed. Separate IP origins require separate login sessions; up to four active sessions are supported. Use a trusted network, avoid overlapping subnets, and do not expose the HTTP dashboard to the public internet.

This revision restores original logic evaluation semantics; rules may override manual outputs on the next DI change. Test without external loads before using the toolkit and use hardware safety interlocks. The original dashboard displays live DO states, while its history counters are for DI. Verify the original MQTT/Node-RED integration and all I/O before release.

Only the approved training assets should be distributed. Never commit real credentials or service tokens. This source package has not been compiled or hardware-tested as v3.0.
