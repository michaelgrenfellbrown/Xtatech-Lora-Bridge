# Xtatech LoRa Bridge

Reads data from a USB/serial LoRa receiver, publishes it to an MQTT broker, and provides a web interface for status, configuration, diagnostics, and a local terminal.

## 1. Prepare a fresh Linux installation

These instructions target Debian, Ubuntu, or Raspberry Pi OS with `apt` and `systemd`. The installer does not support other distributions unchanged.

You need:

- A regular Linux user account with `sudo` access. Log in as that user and run the commands below; do not start from a root shell, because the installer uses `SUDO_USER` to select the service account.
- Internet access to download system packages, the repository, and Python dependencies.
- A connected USB/serial LoRa receiver and its baud rate (default: `115200`).
- An existing, reachable MQTT broker, including its address, port, and credentials. The installer installs MQTT command-line clients, but does **not** install a broker.

If using a Raspberry Pi, install Raspberry Pi OS, configure networking and your user account, and enable SSH during OS setup if you intend to administer it remotely.

Install the tools used in this guide:

```bash
sudo apt update
sudo apt install -y git nano
```

## 2. Download the project

Use this exact checkout location if you want to use the web interface's repository installation feature later:

```bash
mkdir -p "$HOME/Downloads"
git clone https://github.com/michaelgrenfellbrown/Xtatech-Lora-Bridge.git "$HOME/Downloads/Xtatech Lora Bridge"
cd "$HOME/Downloads/Xtatech Lora Bridge"
```

If you already copied the full project folder onto Linux, change into that folder instead. The installer needs the Python files, `requirements.txt`, `config.yaml`, and the `web` directory beside `install.sh`; downloading only `install.sh` is insufficient.

Normalize Windows line endings before running the shell scripts:

```bash
sed -i 's/\r$//' install.sh uninstall.sh generate-local-https-cert.sh
```

Always run the installer with `bash`, not `sh`. Using `sudo bash install.sh` also avoids needing to make the file executable.

## 3. Configure the bridge before installation

The installer copies this configuration into `/opt/xtatech-lora-bridge/config.yaml` and immediately starts the service.

```bash
nano config.yaml
```

In nano, save with `Ctrl+O`, press Enter, then exit with `Ctrl+X`.

Edit the existing YAML sections; do not add duplicate sections. Preserve indentation using spaces.

### MQTT

Replace the supplied broker address and example credentials with your own. Choose a unique `client_id` and `gateway_id` if running more than one bridge:

```yaml
mqtt:
  host: "192.168.1.7"
  port: 1883
  username: "YOUR_MQTT_USERNAME"
  password: "YOUR_MQTT_PASSWORD"
  client_id: "xtatech-lora-bridge"
  base_topic: "lora"
  qos: 0
  retain: false
  gateway_id: "pi-zero2-gw01"

  discovery:
    enabled: false
    prefix: "homeassistant"
    expire_after_s: 7200
    republish_interval_s: 3600
```

The IP address above is an example, not a broker provided by this project. If your broker allows anonymous connections, use empty strings for the username and password. To use Home Assistant MQTT discovery, enable the existing `mqtt.discovery.enabled` setting and configure Home Assistant's MQTT integration to use the same broker.

### Serial receiver

The default automatically searches for a serial device:

```yaml
serial:
  port: "auto"
  baud: 115200
  timeout_s: 1.0
  reconnect_delay_s: 2.0
```

When `serial.port` is `auto`, device names and USB metadata are checked first for a Heltec receiver, then for a SenseLoRa/Makerfabs receiver. On Raspberry Pi, automatic selection ignores the built-in UART (such as `/dev/ttyS0`) so it cannot be mistaken for the USB receiver. If both named receivers are connected, Heltec is preferred; the SenseLoRa is selected when Heltec is absent or cannot be opened. The selected receiver family and candidate details are shown on Diagnostics. Set `serial.port` to an explicit path only when intentionally using a UART.

If several serial devices are connected, select the receiver explicitly. List persistent device paths with:

```bash
ls -l /dev/serial/by-id/
```

Set `serial.port` to the full path shown, or use a device path such as `/dev/ttyACM0` or `/dev/ttyUSB0`. Use the baud rate required by your receiver.

### Packet freshness and watchdog

The bridge now separates serial-port presence, receiver health, and accepted sensor packet freshness. Heltec receiver heartbeat data is used when available; SenseLoRa health is inferred from the serial connection and recent packets. The default watchdog reports stale packets and does not reboot the Pi, since sensors may report infrequently. Set `monitoring.packet_stale_after_s` and `monitoring.node_stale_after_s` longer than the normal reporting interval for your slowest sensors.

```yaml
watchdog:
  enabled: true
  no_serial_data_s: 1800
  reboot_only_if_port_missing: true
  reboot: false
```

The installer preserves your existing `config.yaml`, adds new defaults, disables web-page token login, raises MQTT delivery to QoS 1, and leaves host reboot disabled. It continues to generate a separate token for the optional terminal. If you explicitly enable host reboot later, keep `reboot_only_if_port_missing: true` and set a threshold above the longest expected sensor interval.

### Web access

The defaults listen on all network interfaces at port `8088` and use the local HTTPS certificate generated by the installer:

```yaml
web:
  host: "0.0.0.0"
  port: 8088
  ssl_certfile: "certs/local.crt"
  ssl_keyfile: "certs/local.key"
  require_token: false
  token: ""
```

The web pages open directly without a login prompt; the configured port (8088 by default) is the access boundary for now. The web token setting is ignored while `require_token` is false. The optional local terminal at `/terminal` keeps its separate token, generated by the installer. Keep port 8088 limited to your trusted LAN or private VPN, and do not forward it directly from the public internet.

## 4. Install and start the service

From the project folder, run:

```bash
sudo bash install.sh
```

The installer:

- Installs Python 3, virtual environment support, pip, Git, OpenSSL, CA certificates, MQTT clients, and NetworkManager.
- Copies the application and configuration into `/opt/xtatech-lora-bridge`.
- Creates a Python virtual environment and installs `requirements.txt`.
- Generates a self-signed HTTPS certificate and private random web and terminal tokens.
- Adds your user to the `dialout` group for serial access.
- Disables system sleep, disables NetworkManager Wi-Fi power saving, and restarts NetworkManager. A remote connection may briefly drop.
- Adds `usbcore.autosuspend=-1` to the Raspberry Pi boot command line when a supported boot command-line file exists.
- Grants the service user passwordless access to the reboot command and to the installer at the expected Downloads checkout path.
- Enables and starts the `xtatech-lora-bridge` systemd service, including automatic startup after reboot.
- Preserves the installed MQTT and serial configuration when updating, fills missing settings from defaults, and keeps authenticated web access enabled.
- Installs a daily backup timer for the bridge configuration and HTTPS certificates in `~/xtatech-lora-backups`.

After a successful installation, reboot once to apply group membership and any boot configuration change:

```bash
sudo reboot
```

## 5. Open and verify the bridge

After reconnecting, check the service and find the machine's LAN IP address:

```bash
sudo systemctl status xtatech-lora-bridge --no-pager
hostname -I
```

Open `https://<LINUX_IP>:8088` in a browser, replacing `<LINUX_IP>` with the machine's LAN address. For example: `https://192.168.1.50:8088`.

The generated certificate is self-signed, so a browser certificate warning is expected. Check that you are connecting to your own machine before accepting the certificate. If a firewall is enabled, allow TCP port `8088` from the trusted LAN using that firewall's configuration.

Useful pages:

| Path | Purpose |
| --- | --- |
| `/` | Main bridge interface |
| `/diagnostics` | Serial and application diagnostics |
| `/services` | Service and repository controls |
| `/metrics` | System metrics |
| `/ssh` | SSH status |
| `/terminal` | Local shell terminal; requires its separate terminal token |
| `/healthz` | Public process-liveness check for an independent uptime monitor |
| `/readyz` | Readiness check; returns HTTP 503 if MQTT, serial, receiver, or sensor freshness is degraded |

The SSH page does not install an SSH server. If remote SSH access is required, enable it separately in your OS.

### Remote access and data flow alerts

For remote management, install Tailscale on the Pi and on your admin device, sign both into the same private tailnet, and open `https://<PI_TAILNET_IP>:8088`. Alternatively, configure WireGuard on your router or a dedicated VPN host and allow bridge access only over that private network. Keep SSH key based and disable password SSH login after confirming key access works. The bridge pages currently have no web login, so restrict access at the network/router firewall.

Run a separate uptime monitor (for example, Uptime Kuma on another always-on host) over that private network against `/healthz` and `/readyz`. `/healthz` checks that the app process responds; `/readyz` also checks MQTT, USB serial, the Heltec status heartbeat, and whether packets are within the configured freshness window. Monitoring from another host can notify you when the Pi itself loses power or network access.

The bridge publishes its heartbeat to `lora/_gateway/<gateway_id>/state` and retained availability to `lora/_gateway/<gateway_id>/availability`. An MQTT Last Will marks the gateway `offline` if the process or network disappears; normal shutdown publishes `offline` directly. Sensor messages use QoS 1 and are placed in a bounded in-memory queue while MQTT is down, then sent after reconnection. Sensor readings remain non-retained so an old value is not mistaken for fresh data after a restart. The queue defaults to 1,000 messages; messages older than a Pi restart are not persisted, and messages beyond the queue limit are counted as dropped.

Copy [automations-lora.yaml](home_assistant/automations-lora.yaml) into Home Assistant's automation configuration to get gateway-offline, receiver-health, low-disk, gateway-data-stale, and individual-node-stale notifications. Its 30-minute thresholds are examples; change them to exceed each node's normal report interval. The individual-node automation assumes the node entity IDs generated by this project. Replace `persistent_notification.create` with your preferred mobile or email notification action if desired.

The `/diagnostics` page distinguishes an open USB port, the Heltec firmware heartbeat, and fresh sensor packets. The receiver reports LoRa packet count, radio restart count, last RSSI/SNR, and its own uptime. A nonzero radio restart count with a missing packet points toward RF settings, transmitter schedule, antenna, or sensor power; a missing receiver heartbeat points toward USB or receiver firmware.

### Backups, power, and restore

The daily systemd timer stores private archives in `~/xtatech-lora-backups`, retaining the last 30 days. Archives contain `config.yaml`, the local HTTPS certificate and private key, and the installed revision marker. Copy the backup directory to another machine or NAS regularly; local backups alone do not protect against SD card failure or theft.

To restore on a replacement Pi, install the bridge, stop the service, extract the latest archive into `/opt/xtatech-lora-bridge`, restore ownership to the service user, then start the service. Preserve the archive's restrictive permissions because it includes MQTT credentials and the HTTPS private key. Use a UPS sized for both the Pi and network equipment (router/access point and MQTT broker if local) to cover brief outages; configure the UPS to shut down the Pi cleanly before its battery is exhausted.

Check recent application logs:

```bash
sudo journalctl -u xtatech-lora-bridge -n 100 --no-pager
```

Confirm the interface reports a working serial connection and MQTT connection. To watch published MQTT data, substitute your broker details:

```bash
mosquitto_sub -h YOUR_BROKER_IP -p 1883 -u 'YOUR_MQTT_USERNAME' -P 'YOUR_MQTT_PASSWORD' -t 'lora/#' -v
```

Omit `-u` and `-P` for an anonymous broker. This command exposes credentials in the command arguments and potentially shell history; use a test account where appropriate. Press `Ctrl+C` to stop. With the default base topic, parsed node state is published to `lora/<node_id>/state`.

## 6. Change configuration after installation

The running service reads the installed copy, not the checkout's copy:

```bash
sudo nano /opt/xtatech-lora-bridge/config.yaml
sudo systemctl restart xtatech-lora-bridge
sudo systemctl status xtatech-lora-bridge --no-pager
```

The web interface also provides configuration controls. Keep a private backup of the active configuration, which contains MQTT credentials and terminal tokens:

```bash
mkdir -p "$HOME/xtatech-backups"
chmod 700 "$HOME/xtatech-backups"
sudo cp /opt/xtatech-lora-bridge/config.yaml "$HOME/xtatech-backups/config.yaml"
sudo chown "$(id -un):$(id -gn)" "$HOME/xtatech-backups/config.yaml"
chmod 600 "$HOME/xtatech-backups/config.yaml"
```

Repeat the backup before updates if configuration has changed. This command replaces an earlier backup at the same path.

Common service commands:

```bash
sudo systemctl restart xtatech-lora-bridge
sudo systemctl stop xtatech-lora-bridge
sudo systemctl start xtatech-lora-bridge
sudo journalctl -u xtatech-lora-bridge -f
```

Press `Ctrl+C` to stop following the logs.

## 7. Update an existing installation

**Reinstalling overwrites the installed `config.yaml` with the checkout's copy.** First back up the active configuration using the commands above. Then:

```bash
cd "$HOME/Downloads/Xtatech Lora Bridge"
git status --short
git pull --ff-only
sed -i 's/\r$//' install.sh uninstall.sh generate-local-https-cert.sh
```

If Git reports conflicting local edits, resolve or save them before proceeding; do not discard your configuration to force the update. Review any configuration changes introduced by the update, then copy your backed-up configuration into the checkout and incorporate any new settings needed:

```bash
cp "$HOME/xtatech-backups/config.yaml" config.yaml
nano config.yaml
sudo bash install.sh
sudo systemctl status xtatech-lora-bridge --no-pager
```

Existing certificate files are preserved by the installer. Keep credentials in your local configuration and do not commit them to Git.

## 8. Troubleshooting

### `invalid option name`, `pipefail`, or `bash\r` errors

These usually indicate Windows CRLF line endings, or that the script was run with `sh`. From the project folder:

```bash
sed -i 's/\r$//' install.sh
sudo bash install.sh
```

### `User 'user' not found`

The installer could not identify a normal sudo user. Exit the root shell, log in as your regular account, and run `sudo bash install.sh` from there.

### Serial receiver missing or no data

Check the USB cable, receiver power, selected device path, baud rate, and whether the receiver is actually transmitting. Inspect devices and kernel messages:

```bash
ls -l /dev/serial/by-id/
sudo dmesg | tail -n 50
```

To examine raw serial data, stop the bridge first so both programs do not read the receiver at once. Run this after the installation reboot so your login has `dialout` membership:

```bash
sudo systemctl stop xtatech-lora-bridge
/opt/xtatech-lora-bridge/.venv/bin/python /opt/xtatech-lora-bridge/serial_probe.py --port auto --baud 115200 --seconds 30
sudo systemctl start xtatech-lora-bridge
```

For a specific receiver, replace `auto` with its full serial device path. Restart the service even if the probe reports an error.

### MQTT disconnected

Verify the broker address, port, credentials, broker permissions, and network reachability. Test with `mosquitto_sub` as shown above, then inspect the bridge logs. Installing the bridge does not create the MQTT server or its users.

### Web interface unavailable or service fails

Check the machine's current IP address, use HTTPS on port `8088` with the default configuration, and inspect status and logs:

```bash
sudo systemctl status xtatech-lora-bridge --no-pager
sudo journalctl -u xtatech-lora-bridge -n 100 --no-pager
sudo ss -ltnp | grep ':8088'
```

Configuration edits must remain valid YAML. If either configured TLS file is missing, the application logs a warning and starts using HTTP instead. Restore the certificate files or explicitly set both `web.ssl_certfile` and `web.ssl_keyfile` to empty strings if HTTP is intended, then restart the service.

### Machine reboots every 15 minutes

The current default does not reboot the Pi for missing LoRa data. Check `watchdog.reboot` and set it to `false`; then restart the bridge. Use the `/diagnostics` page to distinguish a missing serial port, missing Heltec heartbeat, stale packets, and MQTT disconnection.

## 9. Uninstall

Back up the installed configuration first if you want to retain it. Uninstall removes the installed application directory, including its configuration and certificates:

```bash
cd "$HOME/Downloads/Xtatech Lora Bridge"
sed -i 's/\r$//' uninstall.sh
sudo bash uninstall.sh
```

This stops and disables the bridge and backup timer, removes their units and sudoers rule, removes the Wi-Fi power-saving override, and unmasks the system sleep targets. It keeps the Downloads checkout, installed OS packages, and backup archives in `~/xtatech-lora-backups`. It also leaves the service user's `dialout` membership and any `usbcore.autosuspend=-1` boot option in place.

To also delete the Downloads checkout, use `sudo bash uninstall.sh --purge-downloads` instead. This deletes that source folder and any local edits in it.

## 10. Consolidated project record — 3 November 2026

This section began as a technical handover on 3 November 2026. The current local bridge version is **2.2.0**; historical Git and chat details below are not a claim about the deployed Pi or remote repository.

### System and data flow

```text
LoRa sensor nodes
    -> Heltec HTIT-WSL_V3 receiver (Arduino sketch in this repository)
    -> USB/serial, normally 115200 baud, 8N1, no flow control
    -> Python bridge on Linux / Raspberry Pi
    -> MQTT broker
    -> Home Assistant MQTT entities and Lovelace dashboard

Python bridge -> HTTPS web interface, live packets/logs,
                 serial diagnostics, metrics, configuration, service controls
```

The repository includes the Heltec HTIT-WSL_V3 868 MHz receiver sketch as well as the serial-to-MQTT gateway. Sensor transmitter firmware and probe calibration remain in their respective hardware projects.

### Completed bridge and management work

- Built an asynchronous FastAPI application served by Uvicorn, with pyserial input, Paho MQTT publishing, and YAML configuration.
- Added automatic serial-port selection and reconnect behavior. Candidate devices, open attempts, raw input, parsed packets, parse drops, and last errors are exposed for diagnosis. Missing serial hardware leaves the application running and retrying.
- Added JSON extraction, automatic key/value parsing, and explicit raw mode. Numeric and boolean key/value fields are converted where supported. The default maximum processed line length is 4096 characters.
- Added configurable node-ID lookup using `ID`, `id`, `device_id`, `node`, `devEui`, `deveui`, and `name`. ID-key matching is case-insensitive; the resulting node ID retains its value's casing.
- Added MQTT state publication, optional Home Assistant discovery, and gateway heartbeat publication. Existing payload timestamps are preserved; `ts` and UTC `ts_iso` are added when absent. RSSI can be extracted from serial text when it is missing from the payload.
- Added MQTT QoS 1 publishing, a retained availability topic with Last Will, and a bounded in-memory queue for broker interruptions.
- Added separate serial-port, receiver-heartbeat, radio-ready, and packet-freshness health signals; a USB receiver heartbeat reports LoRa count, radio restarts, RSSI/SNR, and uptime.
- Added optional web login, health/readiness endpoints, stale-data and node-age reporting, daily configuration/certificate backups, and Home Assistant alert examples.
- Added live packet/log WebSocket streams, bounded in-memory packet and log buffers (defaults: 300 and 800), latest-node data, node removal, and sorted node display. These buffers are not persistent historical storage.
- Added web configuration view/save/apply, service restart, system reboot, SSH status, system metrics, and a local shell terminal with its own token and session limit.
- Added CPU/load/temperature, memory/swap, disk, network, process, and Raspberry Pi throttling metrics where the host supports them.
- Added repository download/update and install controls with progress reporting. Install eligibility compares the Downloads checkout against the expected repository HEAD and the installed commit marker.
- Added visible app version information, local HTTPS certificate generation, Linux service installation, serial permissions, watchdog reboot support, and an uninstall script.

Pinned Python dependencies in `requirements.txt`: FastAPI 0.115.0, Uvicorn 0.30.6 (standard extras), pyserial 3.5, paho-mqtt 2.1.0, and PyYAML 6.0.2.

### Unknown-node filtering fix

Serial packets with a blank or case-insensitive `unknown` derived ID are rejected before discovery, state publication, packet storage, and node counting. A separate guard also checks dedicated name fields such as `name`, `node_name`, `node-name`, and `nodeName`, so a valid `ID` cannot bypass a name explicitly set to `unknown`. Node counting has an additional defensive guard.

Rejected lines remain visible in serial diagnostics/logs and count as parse drops. They still represent serial activity; they do not become valid nodes. Explicit raw mode uses the ID `raw`. Old entities or retained messages created before the fix are not automatically removed by this filter.

### MQTT topics and gateway heartbeat

| Topic with current defaults | Content |
| --- | --- |
| `lora/<node_id>/state` | Parsed node JSON including available measurements and timestamps |
| `lora/Aqua101/state` | Above-ground Aqua101 measurements |
| `lora/Lux01/state` | Lux01 measurements |
| `lora/_gateway/pi-zero2-gw01/state` | Gateway heartbeat and health |

Node topics are case-sensitive. The manual YAML was corrected to match capitalized IDs. Changing `mqtt.base_topic`, `mqtt.gateway_id`, or `heartbeat.topic` also requires updating the manual generator/YAML and any dashboard references.

The default heartbeat interval is 30 seconds. The gateway payload includes MQTT availability, serial port status, receiver heartbeat/radio state, packet age/freshness, stale node IDs, MQTT offline queue depth/drop count, free disk, and the previous heartbeat fields. Nodes seen remains an in-process count of distinct accepted node IDs, not a count of currently online transmitters.

Historical MQTT Explorer evidence supplied on 28 October 2026 showed the gateway connected to MQTT with serial OK, one node seen, and Lux01 publishing readings. This was a historical observation, not a live check performed for this export.

### Home Assistant manual MQTT configuration

The generated manual integration contains **145 entities**: 139 sensors and six binary sensors across 15 sensor nodes and one gateway.

| Device group | Exact MQTT node IDs | Entities per device | Payload fields |
| --- | --- | --- | --- |
| Buried probes | `Aqia01`, `Aqua02`, `Aqua03`, `Aqua04`, `Aqua05`, `Aqua06`, `Aqua07`, `Aqua08`, `Aqua09`, `Aqua010`, `Aqua011`, `Aqua012`, `Aqua013` | 8 | `bat`, `temp`, `humi`, `PH`, `SLEEP`, `COUNT`, `rssi`, `ts_iso` |
| Above-ground probe | `Aqua101` | 9 | `bat`, `temp`, `humi`, `eco2`, `lux`, `SLEEP`, `COUNT`, `rssi`, `ts_iso` |
| Lux sensor | `Lux01` | 9 | Same above-ground fields, including receiver-measured `rssi` |
| Gateway | `pi-zero2-gw01` | 23 | Availability, MQTT/serial/receiver/radio/packet health, heartbeat, receiver metrics, MQTT queue, disk space, uptime, IP, and last serial data |

`Aqia01` is the actual configured spelling, not `Aqua01`. The topic ID `Aqua012` uses the dashboard/entity slug `aqua12` for compatibility. Preserve these conventions unless you deliberately migrate the existing entities.

The Heltec receiver now adds receiver-measured RSSI to JSON packets, so Lux01's manual MQTT entities include RSSI as well as its other readings.

To use the manual configuration:

1. Configure Home Assistant's MQTT integration to connect to the same broker.
2. Keep `mqtt.discovery.enabled: false` in the bridge configuration for this manual setup.
3. Merge the project's `mqtt.yaml` into your Home Assistant configuration. Preserve any unrelated existing MQTT entries.
4. Include it from `configuration.yaml` using the following entry, adapting an existing MQTT section rather than creating a duplicate.
5. Check Home Assistant configuration and restart Home Assistant. Confirm actual entity IDs in Home Assistant before adding dashboard cards.

```yaml
mqtt: !include mqtt.yaml
```

The bridge does not edit Home Assistant's files or automatically update this manual YAML. To regenerate the project file, run from the source checkout:

```bash
python3 generate_mqtt_yaml.py
```

This overwrites `mqtt.yaml`. Change node definitions or fields in the generator first and preserve any manual additions elsewhere before regenerating.

An alternative optional discovery publisher exists in `app.py`, including Aqua101 air/light support. Enabling it alongside the manual definitions can create overlapping entities. The manual Lux01 addition does not imply that every discovery schema was extended identically.

### Measurement update-time fix

The Aqua101 investigation found that unchanged measurements could have old Home Assistant state timestamps while last-seen continued advancing. Added `force_update: true` to node sensors in both the discovery definitions and manual YAML generator/output, allowing repeated identical readings to generate state updates.

Use the payload's `ts_iso` / Last Seen entity to identify the latest received measurement packet. A value's `last_changed` can still remain old when its numeric value is unchanged. This change does not make separate Home Assistant entities update atomically or synchronize a transmitter's internal sampling.

### Lovelace dashboard work

`lovelace-probes.yaml` provides reusable buried-probe and above-ground row templates, compact status/readings, and 24-hour graphs. Aqua101 uses its own air/light row, with temperature, humidity, and lux graphs sized to match the other rows. The probe view also includes gateway connection, serial status, nodes seen, uptime, and heartbeat badges.

The probe rows depend on the custom cards `button-card`, `mini-graph-card`, and `decluttering-card`, plus `card-mod`. Install/register these resources separately in Home Assistant. Merge the templates and desired views into the dashboard's raw YAML configuration.

The supplied file is a broader site dashboard: it also references existing pumps, boreholes, water meters, schedules, trackers, weather equipment, and other entities. Those references do not create those integrations or devices. Scheduler and compass cards require their respective custom resources if those views are retained.

The current probe view has no Lux01 row and omits Aqua08 even though both have MQTT definitions. Add rows using the appropriate templates if needed. Its ONLINE label checks for an available last-seen entity rather than calculating packet age; it is not a reliable stale-node alarm.

### File inventory

| File or folder | Purpose |
| --- | --- |
| `app.py` | Bridge, MQTT/discovery, web/API, diagnostics, terminal, update controls, heartbeat/watchdog |
| `config.yaml` | Runtime settings; configure broker, serial, web, heartbeat, watchdog, terminal |
| `requirements.txt` | Pinned Python dependencies |
| `install.sh` | Debian-family installer and systemd setup |
| `ops/` | Daily private configuration backup script and systemd timer |
| `home_assistant/automations-lora.yaml` | Gateway offline, stale sensor, and low-disk notification examples |
| `heltec_htit_wsl_v3_receiver/` | Arduino IDE sketch and setup for the Heltec HTIT-WSL_V3 receiver |
| `uninstall.sh` | Service/application removal and optional Downloads purge |
| `generate-local-https-cert.sh` | Standalone self-signed certificate helper |
| `serial_probe.py` | Raw serial diagnostics command |
| `generate_mqtt_yaml.py` | Source definitions and generator for manual HA MQTT entities |
| `mqtt.yaml` | Generated manual Home Assistant MQTT include |
| `lovelace-probes.yaml` | Site dashboard and probe templates |
| `web/index.html` | Main live bridge interface |
| `web/diagnostics.html` | Serial diagnostics interface |
| `web/services.html` | Service and repository controls |
| `web/metrics.html` | Host metrics interface |
| `web/ssh.html` | SSH status interface |
| `web/terminal.html` | Local terminal interface |
| `web/xtatech.png` | Branding image |
| `app.py.old`, `web/index.html.old` | Legacy local copies; not installed by the installer |
| `.gitignore` | Ignores caches, virtual environments, certificates, temporary files, and environment files |

### Recorded Git history

Dates below are the local commit dates, which can differ from the dates of later project chats.

| Date | Commit | Completed change |
| --- | --- | --- |
| 2026-06-05 | `3f0e092` | Initial Xtatech LoRa Bridge project |
| 2026-06-05 | `f700c89` | Raspberry Pi repository update action |
| 2026-06-05 | `47f7957` | Gate install action on a newer verified download |
| 2026-06-05 | `ba0ddd9` | Show application version in headers |
| 2026-08-03 | `d39d21f` | Uninstall script and sorted nodes |
| 2026-08-27 | `68fd0f3` | Aqua101 air/light MQTT discovery |
| 2026-08-27 | `7c63dff` | Manual MQTT configuration for Aqua nodes |
| 2026-08-27 | `3ecd819` | Align manual MQTT entities with dashboard |
| 2026-08-27 | `4c5d083` | Move Aqua101 display differences into Lovelace |
| 2026-08-27 | `91f2221` | Match Aqua101 graph sizing |
| 2026-08-27 | `1e941de` | Gateway heartbeat in manual MQTT configuration |
| 2026-08-28 | `97b7f56` | Match manual MQTT topics to capitalized node IDs |
| 2026-08-29 | `96ba824` | Reject unknown node IDs and exclude them from node counts |
| 2026-08-30 | `3db7fda` | Force probe updates and harden unknown-name filtering |

Additional work present locally at export:

- 26 October 2026: fresh-Linux setup instructions and Windows CRLF/`pipefail` troubleshooting added to this README.
- 28 October 2026: eight Lux01 entities added to the generator and MQTT YAML; existing eight gateway entities preserved.
- 3 November 2026: consolidated project record and dated export created.

At the start of this export, `generate_mqtt_yaml.py` and `mqtt.yaml` had uncommitted Lux01 changes, and `README.md` was untracked. Those existing changes were preserved. No new commit, remote push, installation, or live-device change is implied by this documentation update.

### Validation evidence and remaining checks

Historical validation recorded in the project chats:

- Python syntax compilation passed for the unknown-node and force-update changes.
- A direct application import check was blocked by missing local pyserial dependencies; it was not a completed end-to-end filter test.
- Lux01 work passed YAML parsing, unique-ID checks, supplied-payload key checks, generator consistency, and preservation of all eight gateway entities.
- Full Jinja template rendering was not completed in that local environment; the recorded passing check verified template payload-key mappings instead.

For this export, the documentation was checked against current source, commit history, and the available project chats. Export packaging and content checks are recorded in `exports/2026-11-03/EXPORT-NOTES.md`. No live Pi, broker, radio, or Home Assistant acceptance test was performed.

After deploying changes, verify valid node packets reach MQTT, unknown names are dropped and excluded from counts, heartbeat fields advance, and the expected entities update in Home Assistant. Restarting the local checkout does not update the installed Pi service; follow the installation/update instructions above.

### Export contents and scope

The dated export in `exports/2026-11-03/` contains a standalone Markdown copy of this complete README and a ZIP of the current source snapshot, including the local Lux01 changes. The ZIP also includes Git history and user/assistant message records from the three available project chats. These message records omit internal reasoning and tool/command transcripts; they are supplied as historical evidence and can contain superseded instructions.

For sharing, the ZIP's `config.yaml` replaces broker address/credentials and web/terminal tokens with placeholders. The original local configuration is unchanged. The ZIP excludes Git internals, caches, environments, certificates/private keys, previous exports, and legacy `.old` copies. It is a portable source handover, not a disk image, live MQTT history, or Home Assistant backup. Configure it before installation using sections 1–9.
