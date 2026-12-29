# Smart energy monitor (simulation first)

## Architecture
    ESP32 (Wokwi) or Python node --MQTT/mTLS :8883--> Mosquitto --> Telegraf --> InfluxDB --> Grafana
    Browser dashboard <--MQTT over WebSocket :9001 (localhost)--> Mosquitto
    ESP32 <--HTTPS :8443 /fw.bin-- nginx (web)

## Files
    docker-compose.yml             all services
    scripts/certs.sh               CA, server and client certificates
    broker/mosquitto.conf          MQTT listeners
    broker/nginx.conf              dashboard and OTA file server
    web/index.html                 control dashboard
    sim/sim.py                     Python node
    firmware/src/main.cpp          FreeRTOS task, MQTT, OTA, mocked sensor
    firmware/include/logic.h       protection state machine
    firmware/include/model.h       generated model weights
    firmware/{platformio.ini,wokwi.toml,diagram.json}
    cloud/telegraf.conf            MQTT to InfluxDB
    cloud/grafana/ds/ds.yml        data source
    cloud/grafana/dash/{p.yml,energy.json}
    ml/{train.py,model.json}       training and weights
    tests/test_logic.cpp           unit tests
    .github/workflows/ci.yml       CI
    docs/report.md                 report outline, contribution matrix

## Pinout (Wokwi)
| Part | ESP32 pin |
|---|---|
| OLED SDA / SCL (0x3C) | 21 / 22 |
| Relay CH1 / CH2 (active high) | 26 / 27 |
| Current knob CH1 / CH2 (mocked sensor, 0-0.6 A at 12 V) | 34 / 35 |

Real hardware needs the INA219 driver in `readSensor` and a check of relay polarity.

## MQTT and security
| Topic | Direction | Payload | QoS |
|---|---|---|---|
| `energy/data` | node to broker, every 1 s | `{"ch":[{v,i,p,wh,on,why,ml}, ...]}` | 0 |
| `energy/cmd` | dashboard to node | `1on 1off 2on 2off ota`; Python node only: `1stall 1normal 2stall 2normal` | 0 |

Nothing is retained. Port 8883 requires a client certificate signed by the local CA; the certificate CN is the username. Port 9001 has no TLS or login and is bound to localhost. There are no topic ACLs.

## TinyML
2 inputs (V/12, I x 4), 8 tanh neurons, 3 classes (0 normal, 1 stall, 2 no load), 51 parameters. Trained with NumPy on synthetic data: normal 0.10-0.30 A, stall 0.36-0.60 A, no load 0-0.06 A. The accuracy printed is training accuracy on this separable data, not real-world performance. The model reports; it does not switch relays.

## Protection
| Rule | Condition | `why` |
|---|---|---|
| Overload | channel > 4 W for 1 s | `over` (Python node trips at once) |
| Underload | channel < 0.3 W for 5 s | `under` (ESP32 only) |
| Budget | total > 6 W, channel 2 off | `budget` |

The ESP32 ignores the first 3 s after switching on. Trips stay latched until "Turn on".

## Reproduce
Needs WSL2 Ubuntu with Docker Desktop integration and `git unzip openssl g++ python3-numpy python3-venv`.

One command from a fresh clone:

    sh scripts/certs.sh && docker compose up -d

Running certs.sh again replaces the CA: then run `docker compose up -d --force-recreate` and rebuild the firmware.

- Dashboard http://localhost:8080
- Grafana http://localhost:3001/d/energy/energy (admin/admin unless changed)
- InfluxDB http://localhost:8087 (admin/devpassword123)

Wokwi (VS Code with the Wokwi Simulator extension and licence):

    python3 -m venv ~/pio && ~/pio/bin/pip install platformio
    ~/pio/bin/pio run -d firmware
    docker compose stop sim

Open the `firmware` folder, run "Wokwi: Start Simulator". Return with `docker compose start sim`.

OTA: with Wokwi running, change `FW v1` to `FW v2` in main.cpp, then:

    ~/pio/bin/pio run -d firmware
    cp firmware/.pio/build/esp32/firmware.bin web/fw.bin
    curl --cacert certs/ca.crt -I https://localhost:8443/fw.bin   # expect 200
    docker compose exec broker mosquitto_pub -h localhost -p 8883 --cafile /certs/ca.crt --cert /certs/sim.crt --key /certs/sim.key -t energy/cmd -m ota
    docker compose logs web | grep fw.bin

Success: the Wokwi serial monitor reboots and prints `FW v2` on the other partition (app0/app1). Do not restart the Wokwi simulator in between. A failure prints an error instead. OTA images are not signed.

Tests and training:

    g++ -std=gnu++11 tests/test_logic.cpp -o /tmp/t && /tmp/t && echo OK
    python3 ml/train.py

## Screenshot Guide for Gemini & Report
| # | Do first | Must be in frame | Report section |
|---|---|---|---|
| 1 | Wokwi, both knobs near 30%, press "Turn on" if tripped | circuit, OLED CH1/CH2 ON, relays | Firmware |
| 2a | Turn CH1 knob to maximum, wait 2 s | OLED CH1 OFF, knob position, dashboard "too high" | Results |
| 2b | Reset, turn CH1 knob to minimum, wait 9 s | OLED CH1 OFF, dashboard "too low" | Results |
| 3 | `localhost:8080`, Python node. Snap normal; press CH1 "Simulate stall"; snap; "Clear fault", "Turn on"; snap | status "Live data", both channels, model text | Cloud and dashboard |
| 4 | `localhost:8087` > Data Explorer: bucket `energy`, measurement `mqtt_consumer`, fields `ch_0_p`, `ch_0_on`, Submit, "View Raw Data" | rows and `_time` values | Cloud pipeline |
| 5 | Grafana URL above, range 5 min; run normal 1 min, stall 30 s, recover 1 min | all stat cards, three graphs, legends, time range | Results |
| 6a | `docker compose ps` | all six services up | Architecture |
| 6b | `docker compose restart sim telegraf && sleep 20 && docker compose logs --tail=30 broker` | lines with `u'sim'` and `u'telegraf'` | Security |
| 6c | `docker compose exec broker mosquitto_pub -h localhost -p 8883 --cafile /certs/ca.crt -t test -m hi` | the command failing without a certificate | Security |
| 6d | Run the OTA steps | `200`, web log GET, serial `FW v2` | OTA |
| 7 | Run the test command; open GitHub > Actions > latest run | `OK`, green steps, commit ID | QA and CI/CD |

## Known limits
Synthetic training data. No CoAP, BLE, LoRaWAN, 6LoWPAN/RPL, Node-RED or device shadow. Development passwords and keys. Unsigned OTA. Unauthenticated browser listener. Usage data can reveal when people are home: limit retention and delete with `docker compose down -v`.
