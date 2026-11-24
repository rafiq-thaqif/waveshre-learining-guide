# Company dashboard firmware — private training edition

This update is intended for the company's access-controlled learning guide, not a public GitHub Pages repository. Both the firmware binary and source contain the proprietary dashboard and branding. A private repository alone does not necessarily make its Pages site private; verify actual site access before publishing.

## Installation

1. Copy the three root files, `.github/workflows/build-dashboard.yml`, and the entire `firmware/dashboard/` directory into the private guide repository, maintaining paths. No changes to the STA or MQTT firmware folders are needed.
2. Run **Build Company Dashboard firmware** on the intended branch after all files are uploaded. Wait for a successful build and deployment. The generated binary and status JSON will be committed by the workflow. The action uses the original 16 MB board settings, a custom 6 MB app partition and LittleFS. Asset header generation is automatic; do not manually upload the `data` folder to the ESP32.
3. With external loads disconnected, use desktop Chrome or Edge on the HTTPS guide. Open **Guide → Company Dashboard**. Enter Wi-Fi SSID/password (2.4 GHz WPA/WPA2 Personal; 8–63 UTF-8 bytes, or blank for an authorized open network) and a new unique dashboard username and password (8–29 UTF-8 bytes for password, 1–29 for username).
4. Flash, selecting full erase for the first installation (deletes old settings and files). Let first boot finish; the firmware seeds LittleFS with the included web pages, logos and default config. Send settings over USB, then after restart find the IP and open the board dashboard. Log in with your chosen account. To change the network/login, send all four fields again. USB provisioning is allowed to anyone with physical USB access.
5. Verify input/output states with external loads disconnected before connecting a safe test load. Check all original dashboard pages and features before using in class. The original MQTT/RS485/SD/Telegram functions are retained in source, but have not been hardware tested. No external MQTT host or Telegram bot is preconfigured. Configure these only if needed.

## Security and differences

- Removed the source Wi-Fi credentials, original dashboard accounts, original Telegram bot token and chat ID, and original default cloud endpoint. Revoke/rotate previously exposed secrets independently; editing files does not revoke them or remove git history.
- Dashboard credentials and Wi-Fi are stored locally in NVS (not encrypted). The board's original HTTP service is not HTTPS; use a trusted isolated LAN, avoid reuse of passwords, and never port-forward it. MQTT/Telegram TLS behavior from the supplied application is not security-audited. Keep those optional features disabled unless separately reviewed.
- Before provisioning, outputs start OFF and the network/dashboard does not start. Existing files should be erased on first installation to avoid inherited settings. The SD card is not erased by flash erase.
- Arduino CLI compiles firmware on GitHub Actions; the learner does not need Arduino IDE, Node-RED or a separate LittleFS uploader to use this dashboard.
- This is a source-level integration; compilation and physical validation must still be performed.
