# Waveshare Learning Guide

An interactive industrial IoT learning guide for the **Waveshare ESP32-S3-POE-ETH-8DI-8DO**. The project helps learners understand the board, connect it to a network, and monitor and control a training toolkit using the board's eight digital inputs and eight digital outputs.

The guide combines an interactive 3D model, step-by-step connectivity lessons, browser-based firmware installation and a device-hosted Custom Dashboard. Learners do not need Arduino IDE, Arduino libraries or a separate LittleFS uploader to install the supplied firmware. No PLC is required for the toolkit exercises.

**[Open the learning guide](https://waveshare-learning-guide.pages.dev/#home)**

The link above is the project's Cloudflare Pages address. GitHub Pages can also host the guide; the two deployments are managed separately.

## Learning guide overview

| Section | Learning outcomes |
| --- | --- |
| Home | Introduce the board and its industrial IoT capabilities. |
| Meet the Board | Explore an interactive 3D model, identify hardware components and view the simplified internal layout. |
| Connectivity — Wi-Fi Access Point | Demonstrate a direct wireless connection using the official Waveshare factory-test firmware. |
| Connectivity — Wi-Fi Station | Install the generic STA firmware, provision Wi-Fi credentials over USB and discover the router-assigned IP address. |
| Connectivity — Custom Dashboard | Install the toolkit dashboard, access it over Ethernet, configure Wi-Fi and explore monitoring and control. |
| Connectivity — MQTT & Node-RED | Connect the installed Custom Dashboard to a local Aedes broker, monitor inputs and send output commands. |

The connectivity firmware options are alternatives, not prerequisites for one another. A fresh board can be flashed directly with the Custom Dashboard. The MQTT lesson uses that same firmware and does not require another flash.

## Requirements

- Waveshare ESP32-S3-POE-ETH-8DI-8DO, an approved power supply and a USB-C data cable.
- Desktop Google Chrome or Microsoft Edge with Web Serial support; open the learning guide over HTTPS.
- An Ethernet cable and a laptop Ethernet adapter for initial Custom Dashboard setup.
- An authorised 2.4 GHz Wi-Fi network that allows local device-to-device communication for wireless exercises.
- Node.js, Node-RED and the Aedes palette package for the MQTT lesson only. MQTT Explorer is optional.
- A compatible training toolkit or safe test loads for physical I/O exercises.

## Custom Dashboard

The dashboard runs on the Waveshare itself, rather than on GitHub Pages or Cloudflare. Its features include:

- Live monitoring of eight digital inputs and eight digital outputs, with manual output control.
- Digital Output Logic Rules for locally evaluated IF/AND/OR conditions.
- Digital input activation counters and on-time history, process metrics and ESP32 health monitoring.
- Network Config with Wi-Fi setup, password visibility control and connection status.
- MQTT, RS485 Modbus RTU, SD card logging and Telegram integration.

### First-time setup

1. Open **Connectivity → Custom Dashboard** and create a unique dashboard username and password (8–29 bytes for the password).
2. Connect the board over USB-C. Select **Install Custom Dashboard Firmware** and follow the installer. For a clean installation, select full erase after backing up any needed configuration.
3. Select **Connect & Send Dashboard Settings** to save the login. The board restarts. Wi-Fi credentials are not needed at this stage.
4. Connect the board directly to the laptop by Ethernet, keeping USB connected. Confirm the isolated cable connection and select **Enable temporary laptop IP via USB**. Windows IPv4 must already be set to automatic.
5. Open [http://192.168.4.178](http://192.168.4.178) and sign in. If automatic laptop IP assignment fails, follow the manual IPv4 fallback in the guide.
6. Open **Network Config → Wi-Fi Configuration**, enter the authorised network details and save. Use the displayed Wi-Fi IP or **Connect & Find Dashboard IPs** in the learning guide.
7. Connect the laptop to the same local Wi-Fi network as the Waveshare and verify the wireless dashboard works. Disable the temporary laptop DHCP helper and disconnect the isolated Ethernet cable when no longer needed.

| Direct Ethernet setting | Value |
| --- | --- |
| Waveshare static IP | `192.168.4.178` |
| Temporary laptop IP | `192.168.4.176` |
| Subnet mask | `255.255.254.0` (`/23`) |
| Gateway and DNS | None |

The temporary DHCP helper serves one laptop and is disabled on boot. It stops after 15 minutes, on link loss, on reset or when explicitly disabled. Never enable it on a shared LAN. Identical static addresses are suitable only on separate, isolated wired networks. Avoid overlapping wired and Wi-Fi subnets. The board retains its fixed Ethernet address for recovery when it joins Wi-Fi. Guest networks or client isolation may prevent wireless dashboard access.

Resending dashboard settings over USB replaces the login and clears saved Wi-Fi settings; use it only for initial setup or recovery.

## MQTT & Node-RED

The Custom Dashboard has its own MQTT client. The current exercise uses Node-RED with an Aedes broker on the laptop and the supplied [Custom Dashboard MQTT flow](node-red/custom-dashboard-mqtt-flow-with-aedes.json).

The Node-RED editor runs at `http://localhost:1880`. MQTT clients use the laptop's LAN IPv4 address on TCP port `1883`. The imported flow contains an example broker IP that must be replaced with the laptop's real LAN IPv4 address. Topics `esp32/di1` through `esp32/di8` carry input states; `esp32/do1` through `esp32/do8` carry output commands and reported states. Output commands use plain text `1` (ON) and `0` (OFF).

See the [MQTT exercise instructions](node-red/README.md) for installation, configuration and troubleshooting. The older standalone MQTT firmware is retained in the repository for reference, but it is not required by the current exercise.

## Repository structure

```text
.
├── index.html                  # Learning guide pages and installers
├── styles.css                  # Website styling
├── app.js                      # Navigation, USB provisioning and build checks
├── board3d.js                  # Interactive board viewer
├── assets/                     # 3D model and website branding
├── firmware/
│   ├── factory-test/           # Official factory-test image and manifest
│   ├── sta/                    # Generic Wi-Fi Station source and image
│   ├── dashboard/              # Toolkit dashboard source, assets and image
│   └── mqtt/                   # Legacy standalone MQTT package
├── node-red/                   # Current MQTT flow and legacy example
├── .github/workflows/          # Automated firmware builds
└── .nojekyll                   # Static GitHub Pages deployment
```

The internal 3D PCB is an educational reconstruction, not a dimensionally verified engineering CAD model.

## Building and publishing (maintainers)

The repository includes precompiled images and ESP Web Tools manifests. GitHub Actions handles the Arduino CLI, board core and library installation for custom builds. Learners do not need these development tools.

| GitHub Actions workflow | Output |
| --- | --- |
| Build Company Dashboard firmware | `firmware/dashboard/dashboard-network-merged.bin` |
| Build Wi-Fi STA firmware | `firmware/sta/sta-firmware-merged.bin` |
| Build MQTT firmware | `firmware/mqtt/mqtt-aedes-v2-merged.bin` (legacy) |

After changing dashboard source code or embedded web assets, run the dashboard build and verify that the workflow succeeds, the binary exists, and `build-status.json` reports readiness with its generated checksum. Do not manually mark a build ready. The dashboard's internal compatibility version and UI revision must match the installer checks in `app.js`.

To publish on GitHub Pages, configure **Settings → Pages** for the publishing branch and repository root, then check the Pages deployment. A firmware workflow and the Pages deployment are separate; if the compiled files were committed by automation but the site is stale, make a normal commit to trigger Pages again. Refresh the published guide after deployment.

For the manually managed Cloudflare Pages site, deploy the complete updated website directory (including the active firmware images and manifests) after testing, not just a replacement-file ZIP. A new website deployment alone does not update a dashboard already installed on a board; rebuild and reflash for embedded dashboard changes.

See [Firmware packages](firmware/README.md) and the [Custom Dashboard firmware notes](firmware/dashboard/README.md) for more technical details.

## Safety and privacy

- Back up settings and disconnect external loads before flashing or testing output control. Full erase removes existing firmware and stored configuration.
- Use approved low-voltage test loads and hardware safety interlocks. Logic Rules, MQTT and the dashboard are not safety-rated controls; an enabled rule may override manual or MQTT output commands.
- Keep the dashboard and broker on a trusted private network. Local HTTP and the MQTT lesson's TCP connection are unencrypted; do not expose them to the internet or forward their ports.
- Use unique dashboard credentials. The firmware stores settings locally without application-level NVS encryption. Never commit real Wi-Fi passwords, dashboard credentials or service tokens.
- Distribute only authorised training firmware, branding and assets. Refer to upstream terms for manufacturer files and third-party libraries.

## References

- [Waveshare Arduino demo guide](https://docs.waveshare.com/ESP32-S3-POE-ETH-8DI-8DO/Arduino)
- [Official Waveshare demo ZIP](https://files.waveshare.com/wiki/ESP32-S3-POE-ETH-8DI-8DO/ESP32-S3-POE-ETH-8DI-8DO-Demo.zip)
- [Waveshare firmware flashing notes](https://docs.waveshare.com/ESP32-S3-POE-ETH-8DI-8DO/Firmware-Flashing)
