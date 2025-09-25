#include <Arduino.h> //asdasdini
#include <WiFi.h>
#include <HTTPClient.h>//22222
#include <WiFiManager.h>
#include <ArduinoJson.h>
#include <Update.h>

// ===== Config =====
#define FIRMWARE_VERSION "1.0.0"   // เวอร์ชันปัจจุบัน
const char* jsonURL = "http://10.165.55.131/version.json"; // URL JSON OTA

// ===== LINE OA Config (เหมือนเดิม) =====
const char *channelToken = "2xjbX2yN3PIPfUzJ003p27bNLvIKeXvyt3wLPZIPZ2kpznaBitHtjPq3fBXuMeEQMJlyu9EGHJfO29HUQp4l/AJpWkWNVoIbdaWW5rbMhF6iWr6xpYzImCHTdysZeUKHGh5i0sR5ybecuUtwXN1WRgdB04t89/1O/w1cDnyilFU=";
const char *userId = "C9769198a61b1516d32a051009727c78b";

// ===== Task Handles =====
TaskHandle_t TaskA1Handle;
TaskHandle_t TaskA2Handle;
volatile int a2Count = 0;

// ===== ฟังก์ชันส่งข้อความไป Line OA =====
void sendLineOA(const char *message) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin("https://api.line.me/v2/bot/message/push");
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Authorization", String("Bearer ") + channelToken);

    String payload = "{\"to\":\"" + String(userId) + "\",\"messages\":[{\"type\":\"text\",\"text\":\"" + String(message) + "\"}]}";
    int httpResponseCode = http.POST(payload);
    Serial.printf("Line OA response: %d\n", httpResponseCode);
    http.end();
  } else {
    Serial.println("WiFi not connected");
  }
}

// ===== OTA Update Functions =====
void performOTAUpdate(String binURL) {
  WiFiClient client;
  HTTPClient http;

  Serial.println("[OTA] Downloading firmware: " + binURL);
  http.begin(client, binURL);

  int httpCode = http.GET();
  if (httpCode == HTTP_CODE_OK) {
    int contentLength = http.getSize();
    if (contentLength > 0) {
      if (Update.begin(contentLength)) {
        WiFiClient * stream = http.getStreamPtr();
        size_t written = Update.writeStream(*stream);

        if (written == contentLength) {
          Serial.println("[OTA] Written : " + String(written) + " successfully");
        } else {
          Serial.println("[OTA] Written only : " + String(written) + "/" + String(contentLength));
        }

        if (Update.end()) {
          if (Update.isFinished()) {
            Serial.println("[OTA] Update successfully completed. Rebooting.");
            sendLineOA("Firmware Updated! Rebooting...");
            ESP.restart();
          } else {
            Serial.println("[OTA] Update not finished? Something went wrong!");
          }
        } else {
          Serial.println("[OTA] Error Occurred. Error #: " + String(Update.getError()));
        }
      } else {
        Serial.println("[OTA] Not enough space to begin OTA");
      }
    } else {
      Serial.println("[OTA] Content-Length not valid");
    }
  } else {
    Serial.println("[OTA] HTTP GET failed with code: " + String(httpCode));
  }
  http.end();
}

void checkForUpdate() {
  HTTPClient http;
  http.begin(jsonURL);
  int httpCode = http.GET();

  if (httpCode == HTTP_CODE_OK) {
    String payload = http.getString();
    Serial.println("[OTA] JSON: " + payload);

    StaticJsonDocument<512> doc;
    DeserializationError error = deserializeJson(doc, payload);
    if (!error) {
      String latestVersion = doc["version"].as<String>();
      String binURL = doc["url"].as<String>();

      Serial.println("[OTA] Current version: " + String(FIRMWARE_VERSION));
      Serial.println("[OTA] Latest version: " + latestVersion);

      if (latestVersion != FIRMWARE_VERSION) {
        Serial.println("[OTA] New firmware available, starting OTA...");
        sendLineOA(("OTA Update to " + latestVersion).c_str());
        performOTAUpdate(binURL);
      } else {
        Serial.println("[OTA] Firmware is up to date");
      }
    } else {
      Serial.println("[OTA] Failed to parse JSON");
    }
  } else {
    Serial.println("[OTA] Failed to fetch JSON");
  }

  http.end();
}

// ===== Task A1 =====
void TaskA1(void *pvParameters) {
  for (;;) {
    Serial.println("A1");
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// ===== Task A2 =====
void TaskA2(void *pvParameters) {
  for (;;) {
    Serial.println("A2");
    a2Count++;
    if (a2Count >= 5) {
      sendLineOA("A2 ส่งครบ 5 ครั้งแล้ว (Line OA)");
      a2Count = 0;
    }
    vTaskDelay(pdMS_TO_TICKS(5000));
  }
}

// ===== WiFi Manager Setup =====
void setupWiFiManager() {
  WiFiManager wm;
  wm.setDebugOutput(true); // Enable debug output for WiFiManager
  wm.setConfigPortalTimeout(120); // Set config portal timeout to 120 seconds

  if (!wm.autoConnect("ESP32-LineOA-Setup", "12345678")) {
    Serial.println("Failed to connect and hit timeout. Rebooting...");
    ESP.restart();
  }
  Serial.println("WiFi Connected via WiFiManager!");
}

void setup() {
  Serial.begin(115200);
  setupWiFiManager();

  // ===== ตรวจสอบ OTA หลังเชื่อม WiFi =====
  checkForUpdate();

  // ===== สร้าง Task =====
  xTaskCreatePinnedToCore(TaskA1, "TaskA1", 2048, NULL, 1, &TaskA1Handle, 0);
  xTaskCreatePinnedToCore(TaskA2, "TaskA2", 8192, NULL, 1, &TaskA2Handle, 1);
}

void loop() {
  // ตรวจสอบ OTA ทุก 1 ชั่วโมง (3600000 ms)
  static unsigned long lastCheck = 0;
  if (millis() - lastCheck > 3600000) {
    lastCheck = millis();
    checkForUpdate();
  }

  vTaskDelay(pdMS_TO_TICKS(1000));
}
