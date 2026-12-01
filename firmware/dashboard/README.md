# Custom Dashboard v2.1 — Ethernet-first update

**Experimental source patch for the previously supplied Custom Dashboard v2 package. Not a compiled release.** The DHCP packet logic was tested on a host C++ compiler; ESP32 compilation, W5500 socket binding, Windows DHCP interoperability and all hardware tests remain pending. Do not publish as a tested training release until those pass.

## 1. Replace files in GitHub

Back up the current branch, or create `dashboard-v2.1-test`. Copy the contents of `repo-files/` to the root of the existing repository. Preserve relative paths; don't create a `repo-files` folder in GitHub. If you have edited the live files since v2, review/merge those changes first.

| Path | Action |
|---|---|
| `.github/workflows/build-dashboard.yml` | Replace |
| `app.js` | Replace |
| `index.html` | Replace (root learning-guide page) |
| `firmware/dashboard/ESP32_GUI/ESP32_GUI.ino` | Replace |
| `firmware/dashboard/ESP32_GUI/training_dhcp.h` | Add |
| `firmware/dashboard/ESP32_GUI/training_dhcp_protocol.h` | Add |
| `firmware/dashboard/ESP32_GUI/data/config.json` | Replace |
| `firmware/dashboard/ESP32_GUI/data/iot.html` | Replace |
| `firmware/dashboard/ESP32_GUI/data/modbus.html` | Replace |
| `firmware/dashboard/manifest.json` | Replace |
| `firmware/dashboard/build-status.json` | Replace |
| `firmware/dashboard/README.md` | Replace |

Keep all other files, especially the original partition CSV, `embed_assets.py`, remaining dashboard assets, styles, models, other firmware and Node-RED files. Keep earlier binaries as backups. Do not upload the colleague's secrets or manual. Commit these changes together; check that the hidden `.github` path is included. If uploading using GitHub's website, edit/replace `.github/workflows/build-dashboard.yml` at its original path and add the two new headers to the sketch folder. The `tests/` folder in this archive is optional developer-side evidence, not part of `repo-files/` and need not be uploaded.

## 2. Compile on GitHub

Open **Actions > Build Company Dashboard firmware**. The push should trigger a run; otherwise use Run workflow on the relevant branch (workflow dispatch must be available). The job builds with ESP32 core 3.0.2, the existing 16 MiB layout, existing libraries and Settimino 2.1.0. Settimino's main branch is version checked but not commit pinned; the workflow records its revision. No additional library is needed for the DHCP helper. The job generates the embedded web assets and compiles a 16 MiB merged binary. It then commits these two outputs:

- `firmware/dashboard/dashboard-v2.1-merged.bin`
- `firmware/dashboard/build-status.json` (version `2.1.0`, `ready: true`, SHA-256)

The initial status is intentionally `ready: false`; do not change it manually. If Actions fails, inspect the first error, and send the log for diagnosis. If the compile succeeds but publishing fails, check workflow write access / branch protection and rerun from the latest commit. An artifact alone does not make the website ready; both outputs must be in the repository. No v2.1 binary is included in this patch.

## 3. Manually deploy to Cloudflare Pages

Your GitHub repository is not connected to Cloudflare, so updating GitHub does not update your deployed guide. After Actions succeeds, use Code > Download ZIP on the branch containing the generated binary and status, extract it, and check that `index.html` is at the root of the website folder. Deploy the **complete** updated website using your existing Cloudflare Pages manual-upload workflow. Do not deploy only this replacement ZIP. First use a separate access-controlled test/preview deployment if available. Confirm your organization permits distributing the dashboard/branding and third-party libraries before public release. Do not publish real credentials; rotate exposed ones. Keep the previous website deployment or export available for rollback.

## 4. Learner installation (fresh device / clean test)

Use the board's approved power supply, USB-C data cable and desktop Chrome/Edge over HTTPS. Disconnect machinery/external loads. Do not attach a shared Ethernet network during testing.

1. Open Connectivity > Custom Dashboard. Confirm v2.1.0 build ready. Enter a new dashboard username and password (8–29 UTF-8 bytes); leave BOTH Wi-Fi fields blank.
2. Install Custom Dashboard firmware. Select full erase for this clean test. This deletes all existing on-board flash settings, including credentials, counters and filesystem configuration; back up anything needed first. The existing asset loader preserves mutable JSON on non-erasing upgrades, so a clean erase is required to guarantee the new static defaults.
3. Select Connect & Send Dashboard Settings, choose the board's serial port, allow reboot. The board will start the web server without Wi-Fi credentials, after the login has been provisioned. No Arduino/LittleFS uploader on the learner PC.
4. Connect a single Ethernet cable from the board directly to the laptop, keep USB connected, confirm the isolated-link checkbox. Windows Ethernet must be set to obtain IPv4 automatically; this webpage cannot override Windows adapter settings. Click Enable temporary laptop IP via USB. The experimental Ethernet-bound DHCP helper is designed to assign the laptop 192.168.4.176 with mask 255.255.254.0 and no gateway or DNS. The board stays at 192.168.4.178. Wait for assignment and check `ipconfig` if needed. Open http://192.168.4.178 and sign in.
5. In dashboard > Network Configuration > Wi-Fi Configuration, enter your authorized 2.4 GHz network and password, click Save & Connect. Read the Wi-Fi IP shown there (or use Connect & Find Dashboard IPs over USB). Connect laptop to the same Wi-Fi and verify the new Wi-Fi IP in a separate tab. Disable laptop DHCP via USB and unplug the Ethernet cable. Ethernet retains the fixed address unless explicitly changed on the Modbus/network page.

## 5. Network safety and limitations

The DHCP helper is intentionally NOT enabled by default or stored in NVS. It requires an explicit USB command on the current boot, an active link, the expected static IP/mask, and no Ethernet gateway. It listens on UDP port 67 bound specifically to Ethernet; if binding fails it stops rather than using a generic socket. It offers one fixed lease (192.168.4.176), locked to the first eligible client's MAC address. It does not advertise a gateway or DNS and does not implement routing, bridging or NAT. It stops on link loss, Ethernet settings change, reboot, USB disable or after 15 minutes; the offered lease is two hours and may remain on the laptop after disabling the server. Re-enable via USB for another isolated session; the limited window is for onboarding, not a permanent classroom DHCP service. Avoid 192.168.4.0/23 overlap with Wi-Fi or other adapters. The board cannot reliably tell whether a cable leads to a shared switch, so the operator must enforce isolation. A direct link per learner can reuse these addresses; never share these fixed addresses on the same wired LAN. Before PLC/shared-network exercises, disable the helper, unplug the isolated cable and use authorized unique addresses. PLC polling remains disabled by default.

The optional automatic addressing is experimental and depends on the ESP32/W5500 stack and Windows DHCP behavior; a DHCP ACK in status does not prove that Windows configured the address. If automatic addressing fails, disable the helper and use the manual IPv4 fallback: Windows > View Network Connections > dedicated Ethernet > Properties > TCP/IPv4 > 192.168.4.176, subnet 255.255.254.0, gateway/DNS blank. Restore original adapter settings after use. If the adapter is institution-managed, seek permission. If you need to restore the board's default static IP after changing Ethernet settings, use the dashboard over its working Wi-Fi connection, or back up and clean-flash the board.

## 6. Hardware acceptance tests before release

- Build and confirm version, binary size and status. Verify flashing and boot, then provision login with no Wi-Fi.
- Confirm the DHCP helper is disabled before opt-in, then enable on an isolated direct cable. Verify Windows IPv4 192.168.4.176, /23 mask, no gateway/DNS. Confirm login at 192.168.4.178. If no lease, record USB status and Windows `ipconfig /all` (redact MAC and unrelated addresses if sharing). Check with Wireshark on the dedicated link if necessary.
- Join Wi-Fi from the dashboard. Verify both IPs, normal Wi-Fi access and credential persistence after reboot. Try an invalid Wi-Fi password and confirm recovery via Ethernet. Test open and protected Wi-Fi separately. Confirm the DHCP helper remains off after reboot, disable, cable loss and timeout; verify no replies on Wi-Fi. No shared-network DHCP tests without authorization and containment.
- Verify isolated classroom stations can reuse .178/.176 independently. Verify outputs disconnected, I/O polarity, existing MQTT/Node-RED topic flow, Modbus and read-only Siemens PLC monitoring on a separate approved training network.

## 7. Validation performed on this patch

Host C++ packet tests passed for OFFER, ACK, NAK, renewal, malformed requests, foreign server selection, second-client rejection, DHCP decline and exact subnet/lease options without gateway or DNS. JavaScript syntax, HTML IDs, JSON, workflow YAML and shell syntax, asset header generation, and unaffected website sections checked. Neither the full sketch nor the Ethernet socket layer has been compiled against the actual ESP32 SDK in this environment. No physical Waveshare or Windows client was available. Test before rollout.
