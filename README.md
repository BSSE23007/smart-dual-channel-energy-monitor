# Smart Home Load Monitor

**SE461T Semester / Research Project — Smart Dual-Channel Energy Monitor**

A simulation-first IoT system for monitoring the energy consumption of two independent DC loads, identifying abnormal operating conditions, automatically isolating overloaded or underloaded channels, and displaying live and historical measurements.

The implementation integrates ESP32 firmware, FreeRTOS, MQTT over mutual TLS (mTLS), Docker Compose, time-series analytics, a lightweight TinyML classifier, automated CI checks, and an HTTPS firmware-update mechanism.

> **Scope:** The submitted implementation is simulation-first. Wokwi uses potentiometers to emulate current sensors and relay modules to demonstrate switching. A headless Python simulator provides an alternative when Wokwi is unavailable. Physical INA219 sensors and DC fans are the proposed hardware design, not a validated physical implementation.

## 1. Quick Start

### Prerequisites

- Linux or Ubuntu in WSL2 with Docker Desktop integration enabled
- Docker Engine / Docker Desktop and Docker Compose v2
- Git and OpenSSL
- Internet access for Docker images, Python dependencies, and the dashboard's MQTT.js CDN
- Optional firmware simulation: VS Code, PlatformIO, Wokwi Simulator extension and a suitable Wokwi licence

Clone the repository and enter its root directory:

```bash
git clone https://github.com/BSSE23007/smart-dual-channel-energy-monitor.git
cd smart-dual-channel-energy-monitor
```

### Start the complete Docker simulation with one command

Run the following command **once from a fresh clone**:

```bash
sh scripts/certs.sh && docker compose up -d
```

This generates the local certificate authority, server/client certificates and firmware certificate header, then starts all six Docker services. The Python simulator publishes telemetry automatically; no physical hardware is required.

> **Important:** Do not regenerate certificates on every restart. Running `scripts/certs.sh` again replaces the CA and existing certificates. If you intentionally regenerate them, recreate the containers (`docker compose up -d --force-recreate`) and rebuild the firmware before reconnecting Wokwi.

Verify the services are running:

```bash
docker compose ps
docker compose logs --tail=20 broker sim telegraf
```

### Access the applications

| Application | URL | Purpose |
|---|---|---|
| Smart load monitor | [http://localhost:8080](http://localhost:8080) | Live readings and channel control |
| Grafana | [http://localhost:3001/d/energy/energy](http://localhost:3001/d/energy/energy) | Historical analytics |
| InfluxDB | [http://localhost:8087](http://localhost:8087) | Time-series data exploration |

Development defaults: Grafana uses `admin / admin` unless changed; InfluxDB uses `admin / devpassword123` (organization `uni`, bucket `energy`). These are disposable demonstration credentials, not production secrets.

Allow the containers time to initialize. If the web dashboard initially displays **No data**, check the broker, simulator and Telegraf logs.

## 2. Project Features

- Independent monitoring of two load channels.
- Real-time voltage (V), current (A), instantaneous power (W) and cumulative energy (Wh).
- ESP32 local OLED display showing channel state, current, power and energy.
- Automatic overload, underload and total-power-budget protection in firmware.
- Remote channel ON/OFF commands and fault injection in Python simulation mode.
- On-device normal, stall and no-load classification.
- MQTT telemetry using mutual TLS and JSON.
- Historical power, energy and model-class visualization.
- One-command Docker simulation, PlatformIO firmware build and CI tests.
- HTTPS firmware binary staging and OTA update handling, with documented simulation limitations.

## 3. System Architecture

```mermaid
flowchart LR
    subgraph Nodes["Device or simulator — run one at a time"]
        K["2 current knobs"] --> E["ESP32 / FreeRTOS"]
        E --> O["OLED + 2 relays"]
        P["Python simulator"]
    end

    E <-->|"MQTT / mTLS :8883"| M["Mosquitto"]
    P <-->|"MQTT / mTLS :8883"| M
    M -->|"energy/data"| T["Telegraf"]
    T --> I["InfluxDB"]
    I --> G["Grafana"]
    B["Browser dashboard"] <-->|"MQTT over WS :9001"| M
    N["Nginx"] -->|"HTTP :8080"| B
    N -.->|"HTTPS :8443 /fw.bin"| E
```

The device evaluates protection rules locally, independently of the dashboard or analytics pipeline. Both the Python simulator and ESP32 firmware implement a common MQTT telemetry format. Run **one telemetry publisher at a time**, because both use the same topics and the current schema does not include a device identifier.

### Docker services

| Service | Image | Role |
|---|---|---|
| `broker` | `eclipse-mosquitto:2.0` | MQTT broker |
| `sim` | `python:3.12-alpine` | Headless telemetry simulator |
| `web` | `nginx:1.27-alpine` | Browser dashboard and HTTPS firmware-file endpoint |
| `telegraf` | `telegraf:1.32-alpine` | MQTT consumption and data ingestion |
| `influxdb` | `influxdb:2.7` | Persistent time-series storage |
| `grafana` | `grafana/grafana:11.3.0` | Provisioned analytics dashboard |

## 4. Hardware and Firmware

### Proposed physical components

| Quantity | Component |
|---:|---|
| 1 | ESP32 development board (ESP-WROOM-32) |
| 2 | INA219 current and power sensor modules |
| 1 | SSD1306 0.96-inch, 128 × 64 I²C OLED |
| 2 | 12 V DC brushless fans |
| 1 | DC power supply suitable for the fan ratings |
| 1 | Solderless breadboard |
| As required | Jumper wires and USB data/power cable |

The proposed physical circuit requires two separately addressed INA219s and suitable switching hardware for load isolation. Real sensor reads, calibration, and relay polarity/rating checks are not part of the submitted simulation validation.

### Implemented Wokwi circuit

| Component | ESP32 connection |
|---|---|
| SSD1306 OLED (0x3C) | SDA GPIO21, SCL GPIO22 |
| Channel 1 relay | GPIO26, active high |
| Channel 2 relay | GPIO27, active high |
| Channel 1 current knob | GPIO34 |
| Channel 2 current knob | GPIO35 |

The firmware maps a 12-bit ADC reading to simulated current from 0 to 0.6 A, with 12 V assumed while a channel is enabled. The local control task runs on FreeRTOS with a nominal 500 ms delay, and the networking loop publishes telemetry approximately every second. A mutex protects shared channel state.

```text
Power (W) = Voltage (V) × Current (A)
Energy (Wh) increment = Power (W) × elapsed seconds / 3600
```

The current firmware integrates energy with a fixed 0.5 s nominal sample interval; the Python simulator uses 1 s. Energy counters reset when a node restarts.

### Run the ESP32 firmware in Wokwi

First start the Docker services using the Quick Start command if they are not already running. Install the optional tools (Python 3 and venv are required):

```bash
python3 -m venv ~/pio
~/pio/bin/pip install platformio
~/pio/bin/pio run -d firmware
docker compose stop sim
```

1. Open the `firmware/` folder in VS Code.
2. Run **Wokwi: Start Simulator**.
3. Set both potentiometers near 30% for a normal load.
4. Open the browser dashboard and verify that telemetry is updating.
5. Adjust the knobs to demonstrate overload, underload and combined-load protection.

The firmware connects through Wokwi's virtual Wi-Fi and reaches the host broker at `host.wokwi.internal:8883`. A working Wokwi local gateway/host-network path is required.

To return to Python simulation, stop Wokwi first, then run:

```bash
docker compose start sim
```

## 5. Load Protection and Demonstration

| Protection rule | Firmware behaviour | Reason |
|---|---|---|
| Overload | Individual channel exceeds 4 W continuously for 1 s | `over` |
| Underload | Individual channel remains below 0.3 W continuously for 5 s | `under` |
| Combined budget | Both channels enabled and combined power exceeds 6 W; channel 2 is disabled | `budget` |
| Manual control | User issues an OFF command | `manual` |

The firmware waits three seconds after enabling a channel before checking its individual overload/underload thresholds. The combined budget rule is evaluated independently. Trips remain latched until the user selects **Turn on**.

The Python simulator trips overload immediately during its sampling loop and implements the budget rule, but does **not** implement the firmware's timed underload logic.

### Reproduce the key scenarios

| Test | How to reproduce | Expected result |
|---|---|---|
| Normal operation | Start Python simulator, or set Wokwi knobs near 30% | Both channels running at approximately 2.1–2.2 W |
| Overload / stall | Python: click **Simulate stall** on a channel; Wokwi: increase its knob and wait beyond the grace/hold period | Affected channel trips; other channel can remain on |
| Fault recovery | Python: click **Clear fault**, then **Turn on**; Wokwi: restore a normal knob setting, then turn on | Load returns to normal |
| Combined budget | Wokwi: set both knobs near 45% so each is individually below 4 W but total exceeds 6 W | Channel 2 switches off with `budget` |
| Underload | Wokwi: set a knob near zero, then wait through the grace period and 5 s hold | Affected channel switches off with `under` |
| Data pipeline | Open Grafana and InfluxDB Data Explorer | Power, energy and model-class history appears |

The **Simulate stall** and **Clear fault** dashboard controls change simulated current only in Python mode. For Wokwi, use the potentiometers to change current.

## 6. MQTT Communication

| Topic | Direction | QoS | Description |
|---|---|---:|---|
| `energy/data` | Node → broker → subscribers | 0 | Two-channel JSON telemetry, approximately every second |
| `energy/cmd` | Dashboard / test client → node | 0 | Channel control and OTA request |

Messages are not retained. QoS 0 does not provide delivery acknowledgment.

Example telemetry (illustrative values):

```json
{
  "ch": [
    {"v": 12.0, "i": 0.18, "p": 2.16, "wh": 0.025, "on": 1, "why": "", "ml": 0},
    {"v": 12.0, "i": 0.18, "p": 2.16, "wh": 0.025, "on": 1, "why": "", "ml": 0}
  ]
}
```

| Field | Meaning |
|---|---|
| `v` | Voltage in volts |
| `i` | Current in amperes |
| `p` | Power in watts |
| `wh` | Accumulated energy in watt-hours |
| `on` | 1 = enabled, 0 = disabled |
| `why` | Empty when on; fault/manual shutdown reason |
| `ml` | 0 = normal, 1 = stall, 2 = no load |

Commands:

- `1on`, `1off`, `2on`, `2off`: channel ON/OFF.
- `1stall`, `2stall`, `1normal`, `2normal`: Python fault injection/restoration only.
- `ota`: ESP32 firmware update request.

## 7. TinyML Classification

The model is a small fully connected neural network trained in NumPy and exported to C++ and JSON.

| Parameter | Value |
|---|---|
| Input features | Normalized voltage (V/12), scaled current (I × 4) |
| Hidden layer | 8 tanh neurons |
| Output classes | 3 |
| Trainable parameters | 51 |
| Training dataset | 1,800 synthetic samples (600 per class) |
| Training iterations | 4,000 |

| Class | Current range in training data |
|---|---|
| Normal | 0.10–0.30 A |
| Stall | 0.36–0.60 A |
| No load | 0–0.06 A |

Retrain and export the model from the repository root (requires NumPy):

```bash
python3 ml/train.py
```

This overwrites `ml/model.json` and `firmware/include/model.h`. The reported training accuracy is based on deliberately separable synthetic data, not on physical appliance measurements. The model **reports the condition**; the deterministic protection rules determine relay switching.

## 8. Cloud Analytics

Telegraf subscribes to `energy/data` over mTLS and writes flattened JSON fields into InfluxDB:

- Organization: `uni`
- Bucket: `energy`
- Measurement: `mqtt_consumer`
- Example fields: `ch_0_p`, `ch_0_wh`, `ch_0_on`, `ch_0_ml` and equivalent `ch_1_*` fields.

Grafana is automatically provisioned with power, cumulative energy, channel state and model-class panels. InfluxDB persists its history in a Docker named volume.

To inspect raw measurements, open InfluxDB Data Explorer, select the `energy` bucket and `mqtt_consumer` measurement, choose fields such as `ch_0_p` and `ch_0_on`, and submit the query.

A Grafana state panel can display **No data** for a running channel when its empty reason field is missing from the query result; check the power, model and live web readings before interpreting it as a device failure.

## 9. Security and OTA

### Mutual TLS

`scripts/certs.sh` generates a CA, server certificate, separate device/simulator/Telegraf client certificates, and a local firmware certificate header. Mosquitto requires a CA-signed client certificate on port 8883 and uses its common name as the client identity.

Check the authenticated connections:

```bash
docker compose logs --tail=30 broker
```

Negative test — attempt to publish without a client certificate (expected to fail):

```bash
docker compose exec broker mosquitto_pub -h localhost -p 8883 \
  --cafile /certs/ca.crt -t test -m hi
```

The localhost WebSocket listener on port 9001 is anonymous and unencrypted. It is a development-only browser interface. Generated private keys and firmware certificate headers are excluded from Git; do not publish them.

### Firmware update (OTA) demonstration

The checked-in firmware identifies itself as **FW v2**. With that firmware already running, change only the version label to a distinct demonstration version (for example, FW v3) in `firmware/src/main.cpp`, then build and stage the new binary without restarting Wokwi:

```bash
~/pio/bin/pio run -d firmware
cp firmware/.pio/build/esp32/firmware.bin web/fw.bin
curl --cacert certs/ca.crt -I https://localhost:8443/fw.bin
```

The HEAD request should return HTTP 200. Trigger an update using the certificate-authenticated MQTT client:

```bash
docker compose exec broker mosquitto_pub -h localhost -p 8883 \
  --cafile /certs/ca.crt --cert /certs/sim.crt --key /certs/sim.key \
  -t energy/cmd -m ota

docker compose logs web | grep fw.bin
```

A successful end-to-end update would include a GET of the firmware binary, a device reboot and the new version running from the alternate app partition. The current demonstration verified successful compilation and HTTP 200 firmware staging; Wokwi serial output reported `not found otadata` on the factory partition. **End-to-end A/B OTA switching and rollback are not yet verified.** An OTA-capable partition table and appropriate bootloader/simulator configuration are required. Firmware binaries are not independently signed.

## 10. Testing and CI

Run the host-side C++ logic and classifier tests:

```bash
g++ -std=gnu++11 -Wall tests/test_logic.cpp -o /tmp/energy-monitor-test
/tmp/energy-monitor-test && echo OK
```

The GitHub Actions workflow in `.github/workflows/ci.yml` runs on pushes and pull requests. It:

1. Compiles and executes the C++ tests.
2. Generates certificates.
3. Validates Docker Compose configuration.
4. Installs PlatformIO and builds the ESP32 firmware.

This demonstrates continuous integration and firmware-build verification, not automated production deployment or an automated end-to-end OTA test.

### Recorded project results

The project demonstration on 29 December 2026 showed:

| Scenario | Observed result |
|---|---|
| Normal load | Both channels about 2.19 W |
| Channel 1 stall | 5.45 W trigger followed by 0 W; other channel continued |
| Channel 2 stall | 5.38 W trigger followed by shutdown |
| Combined budget | Channel 2 switched off |
| Underload | Channel 1 switched off; channel 2 continued |
| Cloud ingestion | Telemetry stored in InfluxDB and visualized in Grafana |
| mTLS | Authenticated clients connected; unauthenticated test failed |
| C++ tests | Passed |
| Firmware build | 14.7% reported RAM, 74.9% configured program capacity |
| Latest CI at demonstration | Successful in 58 s |
| OTA | Binary staged over HTTPS; complete partition transition unverified |

These values are simulation observations and build results, not hardware accuracy or latency benchmarks.

## 11. Repository Structure

```text
smart-dual-channel-energy-monitor/
├── .github/workflows/ci.yml     # Automated CI
├── broker/                     # Mosquitto and Nginx configuration
├── cloud/                      # Telegraf and Grafana provisioning
├── docs/report.md              # Report and contribution-matrix outline
├── firmware/
│   ├── include/logic.h         # Protection state machine
│   ├── include/model.h         # Embedded model coefficients and inference
│   ├── src/main.cpp            # ESP32 firmware, FreeRTOS, MQTT and OTA
│   ├── diagram.json            # Wokwi circuit
│   ├── platformio.ini          # Firmware build configuration
│   └── wokwi.toml              # Wokwi simulator configuration
├── ml/                         # NumPy training and JSON model export
├── scripts/certs.sh            # Development certificate generation
├── sim/sim.py                  # Headless Python simulator
├── tests/test_logic.cpp        # Unit tests
├── web/index.html              # Live monitoring and control interface
├── .gitignore
├── docker-compose.yml          # Six-service simulation stack
└── README.md
```

The certificate directory, generated `certs.h`, PlatformIO build files and staged `web/fw.bin` are generated locally and intentionally ignored by Git.

## 12. Course Requirement Coverage

| SE461T area | Implementation / evidence |
|---|---|
| Embedded firmware | ESP32, mocked sensor HAL, FreeRTOS, OLED, relay control |
| Constrained networking and protocols | Wi-Fi, MQTT QoS 0, JSON telemetry and control |
| Docker and cloud analytics | Six-service Compose deployment, Telegraf, InfluxDB, Grafana |
| TinyML | C++ and Python inference using generated 51-parameter model |
| mTLS, CI/CD and OTA | Certificate authentication and CI verified; OTA staging supported, complete update unverified |

## 13. Shutdown and Troubleshooting

Stop the stack without deleting stored InfluxDB data:

```bash
docker compose down
```

Restart an existing deployment without replacing its certificates:

```bash
docker compose up -d
```

To intentionally remove the stack **and its stored database volume**, use `docker compose down -v` only after confirming that the historical data is no longer needed. This does not remove the locally generated certificates.

| Issue | Check |
|---|---|
| Dashboard says No data | Verify that sim or Wokwi is active; inspect broker/sim logs and CDN access |
| Broker TLS errors after certificate regeneration | Recreate containers and rebuild firmware against the same CA |
| Wokwi connection fails | Verify firmware build, Wokwi host connectivity, port 8883 and certificate consistency |
| Intermittent or conflicting readings | Ensure only one telemetry node is running |
| Grafana has no telemetry | Check Telegraf logs, InfluxDB initialization and bucket configuration |
| OTA reports missing otadata | Confirm OTA app slots and data partition before claiming update success |

## 14. Limitations and Future Work

- Replace the mocked HAL with real INA219 readings and calibrate against a reference instrument.
- Validate actual fan behaviour and train/evaluate on physical measurements, including ambiguous load conditions.
- Add measured elapsed-time integration, persistent energy counters and device identifiers.
- Add topic ACLs, authenticated HTTPS/WSS dashboard access, secret management and signed OTA images.
- Validate OTA partition switching, rollback and full-stack integration in automated tests.
- Establish explicit telemetry retention and access controls; appliance usage can reveal household activity.
- This is an educational DC simulation, not a production-ready or certified electrical safety system.

## 15. Team

**BS Software Engineering — Information Technology University, Lahore, Pakistan**

| Name | Roll Number | Email |
|---|---|---|
| Ali Sher Afzal | BSSE23007 | bsse23007@itu.edu.pk |
| Hafiz Muhammad Saad Irfan | BSSE23082 | bsse23082@itu.edu.pk |
| Suhaib Kashif | BSSE23108 | bsse23108@itu.edu.pk |

**Course:** SE461T — Semester / Research Project  
**Submission:** December 2026
