# MQTT & Node-RED

This exercise connects the Waveshare Custom Dashboard to a local MQTT broker to monitor eight digital inputs and control eight digital outputs. It uses the Custom Dashboard firmware already installed through the learning guide; no additional firmware flash is required.

## Requirements

- A Waveshare running the Custom Dashboard, reachable from the laptop over the same trusted local network.
- Node.js LTS (20 or newer, as specified by this guide), Node-RED 3.0 or newer, and the `node-red-contrib-aedes` palette package.
- Optional MQTT Explorer for inspecting messages.
- The [Custom Dashboard MQTT flow with Aedes](custom-dashboard-mqtt-flow-with-aedes.json).

## 1. Start Node-RED and Aedes

Install Node-RED according to the Connectivity lesson, then start it:

```sh
node-red -D uiHost=127.0.0.1
```

Open `http://localhost:1880`. In **Manage palette → Install**, install `node-red-contrib-aedes`. Import `custom-dashboard-mqtt-flow-with-aedes.json` using **Menu → Import**. The flow contains an Aedes broker, eight output controls, input/output subscriptions and Debug nodes.

Run `ipconfig` on Windows and find the IPv4 address of the adapter used for the exercise (not the default gateway). Open an MQTT In or Out node, edit its shared broker configuration and replace the example `192.168.1.100` with the laptop's actual LAN IPv4 address. Keep TCP port `1883`. The editor address stays `localhost:1880`; the MQTT broker address used by clients is the laptop's LAN IP.

Confirm the Aedes broker uses TCP port 1883, memory persistence, no TLS and disabled authentication for compatibility with this firmware's MQTT client. Deploy and check that the MQTT In/Out nodes show connected. Do not start a second broker (such as Mosquitto) on the same port.

## 2. Configure the Waveshare

1. Open the Custom Dashboard and sign in. For Wi-Fi access, connect the laptop to the same local Wi-Fi network as the Waveshare; client isolation must not block communication.
2. Open **IoT Configuration → MQTT Broker**. Select **Local Broker**, protocol **TCP**, the laptop's LAN IPv4 address as Broker IP and `1883` as the port.
3. Under **DI / DO MQTT Topics**, configure the topics in the table below to match the imported flow.
4. Set DI1 **Pub ms** to `1000` for an initial periodic test. Leave the other publish intervals at `0`. Save the settings. If topics were changed, reset the board so it reconnects and subscribes to the saved topics.

## 3. Verify messages and control outputs

| Topic | Direction | Content |
| --- | --- | --- |
| `esp32/di1` through `esp32/di8` | Waveshare → broker | Digital input states (`0` / `1`) |
| `esp32/do1` through `esp32/do8` | Waveshare ↔ broker | Output commands and reported output states (`0` / `1`) |

Open the Node-RED Debug sidebar and enable the **Custom Dashboard channel states** Debug node. Check for DI1 messages. Optionally use MQTT Explorer with `mqtt://`, the same laptop LAN IPv4 address, port `1883`, encryption off and blank credentials.

With external loads disconnected, click **DO1 ON** in the imported flow to publish plain-text `1` to `esp32/do1`. Confirm DO1 changes on the actual Waveshare dashboard. Click **DO1 OFF** to publish `0` and confirm the state returns to OFF. Repeat for the remaining outputs only after DO1 works.

The flow subscribes to output command topics, so seeing a command in Debug alone does not prove that the board received it or that the physical output switched. Verify the dashboard and use approved safe loads for physical tests. Enabled Logic Rules may override manual or MQTT commands.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| MQTT disconnected | Aedes is deployed, TCP 1883 is free, all clients use the correct laptop LAN IPv4, and the local network permits communication. |
| No DI messages | DI1 Pub ms is set to 1000, settings are saved, MQTT In is connected and Debug filters are not hiding messages. |
| DO does not change | Exact topic, plain-text payload, reset after topic changes and enabled Logic Rules. |
| Cannot open dashboard over Wi-Fi | Laptop is on the same reachable local Wi-Fi network; check the assigned board IP, guest isolation and any overlapping subnets. |

At the end of the exercise, send OFF commands to each output, verify the actual output states and account for any enabled rules. Restore DI1 Pub ms to `0` if the heartbeat is no longer needed, save settings and stop Node-RED.

## Network and safety notes

The supplied firmware's MQTT client uses unauthenticated, unencrypted TCP for this exercise. Use a trusted isolated or private training LAN, allow inbound broker traffic only on the appropriate private network/subnet, and never expose port 1883 to the public internet. Do not disable Windows Firewall entirely. Use only authorised network access and safe test loads; this is not a safety-rated machine control system.

## Legacy files

`aedes-example-flow.json` and `../firmware/mqtt/` belong to the earlier standalone MQTT exercise. They are retained for reference and are not required for the current Custom Dashboard flow. The active website downloads `custom-dashboard-mqtt-flow-with-aedes.json`.
