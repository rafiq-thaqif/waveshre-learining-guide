# Guide Stage 1 update

## Preserved guide structure

The Guide page still contains exactly four learning tabs: Local I/O Control, Wi-Fi Access Point, Wi-Fi Station, and MQTT & Node-RED. Downloads & Resources and Firmware Installer are separate utility sections above those tabs.

## Added

- Official Waveshare Arduino guide link.
- Official Waveshare demo ZIP download link.
- Official Waveshare firmware flashing instructions link.
- ESP Web Tools browser installer for the official factory-test firmware.
- Local firmware manifest and binary under `firmware/factory-test/`.
- Safety notes and browser/USB requirements.

## Firmware scope

Only the official factory-test binary is offered in this stage. The AP, STA and MQTT example folders in the official ZIP are Arduino source projects; the ZIP did not include separate precompiled `.bin` files for those examples. Those must be compiled and verified before they are added to the installer.

## Technical notes

- Installer library: ESP Web Tools 10 via its official browser module CDN.
- Target chip family: ESP32-S3.
- Factory image flash offset: `0x00`, as specified by Waveshare.
- Manifest sets `new_install_prompt_erase` to `true` so the installer can offer an erase choice instead of silently forcing it.
- `new_install_improv_wait_time` is set to `0` because this factory image is not an Improv Wi-Fi firmware.
- The factory-test firmware is not the custom USB JSON bridge firmware required by the existing Local I/O monitor.

## Deploy

Upload the updated `index.html`, `Waveshare-Digital-Twin.html`, `styles.css`, and the new/updated `firmware/` directory to the repository root. The existing `app.js`, `board3d.js`, `assets/Final_Waveshare.glb`, `local-io3d.js`, and `.nojekyll` are preserved.
