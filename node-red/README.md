# Public MQTT lesson (local, Wi-Fi)

The learning guide includes a collapsible prerequisite section with official downloads and a generated Node-RED flow. This is an educational low-voltage exercise; disconnect real loads when flashing and verify the output polarity and actual operation on the physical board before use.

- Start Node-RED with `node-red -D uiHost=127.0.0.1` and install `@flowfuse/node-red-dashboard` via Manage palette.
- Install Mosquitto. Download `mosquitto-learning.conf`, create `learning.passwd` alongside it using `mosquitto_passwd -c learning.passwd learner`, and start `mosquitto -c mosquitto-learning.conf -v` from that folder. Do not commit password files. Stop an existing broker service if it conflicts. Restrict TCP 1883 to the trusted lab network; do not expose it to the internet. MQTT traffic is unencrypted.
- In the website flash the MQTT firmware after the build is ready, configure Wi-Fi and the PC's LAN IPv4 address, port, unique device ID and local broker credentials over USB. Check status after reboot.
- Download the generated JSON, import into an empty Node-RED flow environment, edit the MQTT broker Security fields to use the same credentials, and deploy. The dashboard is at `http://localhost:1880/dashboard/waveshare`.
- The static JSON is a template: the website substitutes `DEVICE_ID` and port before downloading. DI displays raw GPIO values; DO state is the last successful firmware write, not measured load feedback. Never send retained commands. A fresh broker and unique device ID avoid old retained commands. The device attempts to clear outputs on disconnection; this is not a guaranteed fail-safe.
- MQTT topic contract: `waveshare/<device>/status` (`online`/`offline`), `waveshare/<device>/di/<1..8>/state`, `waveshare/<device>/do/<1..8>/state`, `waveshare/<device>/do/<1..8>/set`. State uses `0`/`1`, or `unknown` for output write failure; command accepts exact `0` or `1`. Status and state are retained; command is not.

## Build and validation

Run the **Build MQTT firmware** workflow after uploading this repository. No precompiled MQTT binary is included; the web flasher remains disabled until the build status is ready. The sketch uses ESP32 Arduino core 3.0.2 and PubSubClient 2.8. The firmware and dashboard have not been physically tested. Verify DI polarity, all eight DO channels with disconnected loads, USB provisioning, broker authentication, reconnection, and dashboard import before publishing the exercise as validated.
