# Smart energy monitor (simulation first)
ESP32 (Wokwi) or Python node -> MQTT over mTLS -> Telegraf -> InfluxDB -> Grafana, plus a control dashboard.

## 1. Set up WSL2 (once)
1. In Windows PowerShell (admin): `wsl --install -d Ubuntu`, then restart.
2. Install Docker Desktop; enable Settings > Resources > WSL integration > Ubuntu.
3. In Ubuntu: `sudo apt update && sudo apt install -y git unzip openssl g++ python3-numpy python3-venv`
4. Unzip inside your Linux home folder: `unzip energy-monitor.zip -d ~ && cd ~/energy-monitor`

## 2. Run (one command after cloning)
    sh scripts/certs.sh && docker compose up

- Control dashboard: http://localhost:8080
- Grafana: http://localhost:3000 (admin / admin), Dashboards > Energy

Demo: press "Simulate stall". The model reports a stall and the channel trips. Press "Clear fault", then "Turn on".
Stop with Ctrl+C. Delete stored data with `docker compose down -v`.

## 3. ESP32 in Wokwi (replaces the Python node)
1. `python3 -m venv ~/pio && ~/pio/bin/pip install platformio`
2. `~/pio/bin/pio run -d firmware`
3. In VS Code (with the WSL extension) install "Wokwi Simulator" and activate its free licence.
4. `docker compose stop sim`, open the `firmware` folder, run "Wokwi: Start Simulator".

The knobs set each fan's current. Below 0.3 W or above 4 W trips the relay. The "Simulate stall" buttons work only with the Python node.

## 4. OTA update
Change the firmware, build, then `cp firmware/.pio/build/esp32/firmware.bin web/fw.bin`.
With Wokwi running:

    docker compose exec broker mosquitto_pub -h localhost -p 8883 --cafile /certs/ca.crt --cert /certs/sim.crt --key /certs/sim.key -t energy/cmd -m ota

## 5. Tests, training, GitHub
    g++ tests/test_logic.cpp -o /tmp/t && /tmp/t && echo OK
    python3 ml/train.py
    git init && git add . && git commit -m "Initial simulation"
Push to GitHub to run CI. Each member should commit their own changes.

## Known limits (state these in the report)
- TinyML is trained on synthetic current data.
- Only Wi-Fi and MQTT. No CoAP, BLE, LoRaWAN or 6LoWPAN/RPL.
- The browser port (9001) has no TLS or login and is bound to localhost.
- Certificates and passwords are for development only. OTA images are not signed.
- The Python node has no under-load trip.
