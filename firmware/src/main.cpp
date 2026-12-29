#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Adafruit_SSD1306.h>
#include <HTTPUpdate.h>
#include <esp_ota_ops.h>
#include "certs.h"
#include "logic.h"
#include "model.h"
extern "C" bool verifyRollbackLater() { return true; }

const int RELAY[2] = {26, 27}, POT[2] = {34, 35};
Chan ch[2]; float v[2], amp[2], wh[2]; int ml[2];
SemaphoreHandle_t lock;
WiFiClientSecure net; PubSubClient mq(net);
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
volatile bool doOta = false;

// HAL: mocked sensor. Replace with INA219 reads on real hardware.
void readSensor(int k, float& volts, float& a) {
  volts = ch[k].on ? 12.0f : 0; a = ch[k].on ? analogRead(POT[k]) * 0.6f / 4095 : 0;
}

void control(void*) {
  for (;;) {
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int k = 0; k < 2; k++) {
      readSensor(k, v[k], amp[k]);
      wh[k] += v[k] * amp[k] * 0.5f / 3600;
      if (ch[k].on) ml[k] = classify(v[k], amp[k]);
      step(ch[k], v[k] * amp[k], millis());
    }
    if (ch[0].on && ch[1].on && v[0] * amp[0] + v[1] * amp[1] > 6) set(ch[1], false, "budget", millis());
    for (int k = 0; k < 2; k++) digitalWrite(RELAY[k], ch[k].on);
    oled.clearDisplay(); oled.setCursor(0, 0);
    for (int k = 0; k < 2; k++) oled.printf("CH%d %s\n%.2fA %.2fW\n%.3fWh\n", k + 1, ch[k].on ? "ON" : "OFF", amp[k], v[k] * amp[k], wh[k]);
    oled.display();
    xSemaphoreGive(lock);
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

void onCmd(char*, byte* d, unsigned int n) {
  String s((char*)d, n);
  if (s == "ota") { doOta = true; return; }
  int k = s[0] - '1';
  if (k < 0 || k > 1) return;
  xSemaphoreTake(lock, portMAX_DELAY);
  if (s.substring(1) == "on") set(ch[k], true, "", millis());
  if (s.substring(1) == "off") set(ch[k], false, "manual", millis());
  xSemaphoreGive(lock);
}

void setup() {
  Serial.begin(115200);
  Serial.printf("FW v2, partition %s\n", esp_ota_get_running_partition()->label);
  for (int k = 0; k < 2; k++) pinMode(RELAY[k], OUTPUT);
  oled.begin(SSD1306_SWITCHCAPVCC, 0x3C); oled.setTextColor(SSD1306_WHITE);
  lock = xSemaphoreCreateMutex();
  xTaskCreate(control, "control", 4096, nullptr, 2, nullptr);
  WiFi.begin("Wokwi-GUEST", "", 6);
  net.setCACert(CA); net.setCertificate(CERT); net.setPrivateKey(KEY);
  mq.setServer("host.wokwi.internal", 8883); mq.setCallback(onCmd); mq.setBufferSize(512);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) { delay(200); return; }
  if (!mq.connected()) {
    if (!mq.connect("esp32")) { Serial.println("MQTT retry"); delay(3000); return; }
    mq.subscribe("energy/cmd");
    esp_ota_mark_app_valid_cancel_rollback();   // new image proved it can connect
  }
  mq.loop();
  if (doOta) {   // A/B update into the other app partition
    doOta = false;
    WiFiClientSecure s; s.setCACert(CA);
    httpUpdate.update(s, "https://host.wokwi.internal:8443/fw.bin");
    Serial.println(httpUpdate.getLastErrorString());
  }
  static unsigned long last;
  if (millis() - last > 1000) {
    last = millis();
    JsonDocument doc;
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int k = 0; k < 2; k++) {
      JsonObject o = doc["ch"].add<JsonObject>();
      o["v"] = v[k]; o["i"] = amp[k]; o["p"] = v[k] * amp[k]; o["wh"] = wh[k];
      o["on"] = (int)ch[k].on; o["why"] = ch[k].why; o["ml"] = ml[k];
    }
    xSemaphoreGive(lock);
    char buf[400]; serializeJson(doc, buf); mq.publish("energy/data", buf);
  }
  delay(10);
}
