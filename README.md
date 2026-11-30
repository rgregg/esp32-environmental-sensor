# ESP32 PoE Environmental Sensor

[![CI](https://github.com/rgregg/esp32-environmental-sensor/actions/workflows/ci.yml/badge.svg)](https://github.com/rgregg/esp32-environmental-sensor/actions/workflows/ci.yml)

Firmware for an **Olimex ESP32-POE-ISO-16MB** that reads Olimex I2C environmental
sensor modules and publishes readings to MQTT and/or HTTP (InfluxDB line protocol
or a JSON webhook). It is configured and updated entirely over the network — no
physical access required after the initial flash.

## Hardware

- **Olimex ESP32-POE-ISO-16MB-IND** — ESP32 with isolated 802.3af PoE, 16MB flash,
  LAN8710 Ethernet PHY.
- Sensors on the **UEXT (I2C)** connector, auto-detected at boot:
  - **MOD-BME280** — temperature, humidity, pressure (BME280 @ `0x76`).
  - **MOD-ENV** — adds a CCS811 air-quality sensor (eCO₂, TVOC @ `0x5A`) alongside
    a second BME280 (@ `0x77`).
- I2C wiring: SDA = `GPIO13`, SCL = `GPIO16`.

Swap MOD-BME280 for MOD-ENV (or run either alone) with no config change — the
firmware probes the bus and publishes whatever sensors are present.

## Enclosure

A 3D-printable, wall-mount PETG enclosure (parametric OpenSCAD) that holds the board and
the MOD-ENV in an isolated, vented sensor chamber lives in
[`hardware/enclosure/`](hardware/enclosure/README.md), with build, print and assembly
instructions.

## Toolchain

PlatformIO with the **pioarduino** platform (arduino-esp32 **core 3.x / ESP-IDF 5.x**).
The platform and a couple of build flags are pinned in `platformio.ini`; see the
comments there for why (16MB flash size, and re-enabling the ESP32's hardware
atomics, which the framework default otherwise disables).

## Build & first flash

The first flash must be over USB serial. **Keep the serial monitor open** — on a
factory-fresh device the firmware generates a random web-UI password and prints
it **once** on first boot.

```
pio run -e esp32-poe-iso -t upload -t monitor
```

You'll see something like:

```
First boot: web UI user='admin' password='k7Rm2xQ9wELp3nVs' (change it in the config page)
```

Record that password now — it is your login until you change it. Then deploy the
board on your PoE switch; no further physical access is needed.

## Configuration

Browse to `http://<devicename>.local/` (default name `esp32-env-<mac>`, shown on
the status page) and log in with `admin` + the first-boot password. On the
**/config** page set:

- Device name, publish interval (default 30 s).
- Network: DHCP (default) or a static IP (address, subnet mask, gateway, optional
  DNS). Static settings are validated on save and take effect after a reboot (there
  is a Reboot button on the config page). With a static IP the board never sends a
  DHCP request. If the stored static settings are invalid it falls back to DHCP and
  says so on the status page.
- MQTT: host, port, user/password, base topic (default `env`), Home Assistant
  discovery (on by default — entities auto-appear in Home Assistant).
- MQTT over TLS (off by default; normally port 8883). The broker certificate is
  always verified, against the built-in Let's Encrypt roots (ISRG Root X1 and X2)
  or a CA certificate you paste in PEM form. If the host is an IP address, also
  set the certificate name (the name the broker's certificate is issued to): the
  certificate is checked against that name, so the device needs no DNS. Expiry
  dates are not checked, because the device has no clock. The status page shows
  the MQTT connection state and the last connect error.
- HTTP: URL, format (`influx` or `json`), optional auth header.
- The UI password (change it from the first-boot random value if you like).

Settings persist in flash (LittleFS) and survive firmware updates.

## Publishing

- **MQTT** (default on): publishes each reading to `<base>/<device>/<reading>` and,
  with discovery enabled, retained Home Assistant discovery configs.
- **HTTP** (default off): POSTs on the publish interval, as InfluxDB line protocol
  or a JSON `{device, readings:{…}}` body.

Both can run at once; each publishes the same reading snapshot.

## OTA updates

1. `pio run -e esp32-poe-iso` → produces `.pio/build/esp32-poe-iso/firmware.bin`.
2. Browse to `http://<devicename>.local/update` and upload the `.bin`.

The device flashes the inactive OTA partition and reboots into it. Once the new
image has connected a publisher (or reached 30 s of healthy uptime) it marks
itself valid; a task watchdog reboots a hung image.

**Limitation:** bootloader-level *automatic* rollback is not active with the
prebuilt bootloader — the protection here is the app-side "mark valid" handshake
plus the watchdog. An image that completely breaks Ethernet would still need a
physical reflash to recover.

## Security

Designed for a **trusted LAN**. Applied protections:

- Every route (status, config, `/api/readings`, OTA) is behind HTTP basic auth.
- No `admin/admin` default — a random password is generated on first boot.
- CSRF Origin check on all state-changing POSTs (`/config`, `/update`).
- Reflected config/sensor values are HTML-escaped; password fields are masked.

Known limitations (deliberately out of scope):

- HTTP basic auth is base64 (cleartext) over plain HTTP — there is no TLS. Anyone
  who can sniff the LAN segment can read the credentials. Do not expose the device
  directly to the internet; put it behind a VPN or reverse proxy with TLS if remote
  access is needed.
- No forced password change and no CSRF token. CSRF protection is an Origin-header
  check only, and it **fails open when no Origin header is present** — non-browser
  clients (curl, scripts) omit it deliberately, and requests are still gated by
  basic auth. Real browser cross-site POSTs do send an Origin and are rejected on
  mismatch, so this covers the practical CSRF vector; closing the gap entirely
  would require a CSRF token (not implemented in this scope).

## Hardening & deployment

The device is designed for a **trusted, segmented network**. Recommended
deployment hardening:

- **Network segmentation (most important).** Put the sensor on an isolated IoT
  VLAN/subnet whose egress is limited to its MQTT/HTTP targets plus DHCP/DNS.
  This is the primary defense against a compromised device pivoting onto the
  rest of your network — firmware cannot substitute for it.
- **No call-home.** The device makes no outbound connections beyond its
  configured MQTT/HTTP publishers (no NTP, telemetry, or update-check), and
  serves only on its Ethernet interface.

Built-in protections:

- **Login lockout.** After 5 failed logins from one IP, that IP is blocked for
  60 seconds (`429 Too Many Requests`), throttling online password guessing.
- **API token for automation.** A random token is generated on first boot
  (printed once on serial alongside the password). Scripts authenticate with
  `Authorization: Bearer <token>` instead of the admin password. Regenerate it
  on the config page to revoke it; regenerating does not change the password.
- **OTA off by default.** Firmware upload (`/update`) returns `403` unless you
  enable it on the config page. It auto-disables again after a successful
  update, so the attack surface is only open while you are actively updating.

## Tests

Host-side unit tests cover the framework-agnostic logic (config JSON round-trip,
InfluxDB formatting, MQTT topic/discovery builders, HTML escaping, CSRF origin
check):

```
pio test -e native
```

## Sensor notes

- The CCS811 (MOD-ENV) needs ~20 minutes of warm-up and a longer burn-in before
  its eCO₂/TVOC readings are trustworthy — early values reading oddly is expected,
  not a fault. It runs in drive mode 3 (one measurement a minute), so the first
  eCO₂/TVOC values appear a few minutes after boot and then update once a minute.
- Self-heating is kept down deliberately. The CCS811's hotplate sits next to the
  BME280 on the same module, the BME280 itself warms up if it samples continuously,
  and the ESP32 is a heat source too. So the CCS811 is pulsed, the BME280 uses
  forced mode (one conversion per read, no oversampling), and the CPU runs at
  80 MHz. Measured in the printed enclosure against a reference thermometer, this
  cut the temperature offset from about +2.9 °C to about +0.75 °C.

## Project status

All firmware compiles for the target, the host unit tests pass, and the firmware
has been verified on the bench (ESP32-POE-ISO-16MB with the MOD-ENV attached):
Ethernet/DHCP and mDNS, live BME280 and CCS811 readings, the web UI and its auth,
CSRF and rate limiting, MQTT state topics and Home Assistant discovery, HTTP
delivery in both `influx` and `json` formats, and OTA round-trips. The board has
only been run from USB power so far; powering it over PoE is not yet exercised.
