#include <Arduino.h>
#include <HardwareSerial.h>
#include <Preferences.h>
#include <WiFi.h>
#include "WS_WIFI.h"
#include "WS_Bluetooth.h"
#include "WS_GPIO.h"
#include "WS_RS485.h"
#include "WS_CAN.h"
#include "WS_RTC.h"
#include "WS_DIN.h"
#include "WS_SD.h"
#include "WS_ETH.h"

uint32_t Simulated_time = 0;
static Preferences wifiPreferences;
static String serialCommandBuffer;

static int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static bool decodeHex(const String &encoded, String &decoded) {
  if ((encoded.length() % 2) != 0) return false;
  decoded = "";
  decoded.reserve(encoded.length() / 2);
  for (size_t i = 0; i < encoded.length(); i += 2) {
    int high = hexValue(encoded[i]);
    int low = hexValue(encoded[i + 1]);
    if (high < 0 || low < 0) return false;
    decoded += (char)((high << 4) | low);
  }
  return true;
}

static String makeDeviceHostname() {
  char suffix[5];
  snprintf(suffix, sizeof(suffix), "%04X", (unsigned int)(ESP.getEfuseMac() & 0xFFFF));
  String result = String("waveshare-") + suffix;
  result.toLowerCase();
  return result;
}

static void emitStaStatus() {
  if (staSSID.length() == 0) {
    Serial.println("{\"type\":\"wifi_status\",\"status\":\"not_configured\"}");
  } else if (WiFi.status() == WL_CONNECTED) {
    IPAddress ip = WiFi.localIP();
    String ipText = ip.toString();
    Serial.printf("{\"type\":\"wifi_status\",\"status\":\"connected\",\"ip\":\"%s\",\"hostname\":\"%s\"}\r\n", ipText.c_str(), staHostname.c_str());
  } else {
    Serial.println("{\"type\":\"wifi_status\",\"status\":\"connecting\"}");
  }
}

static void handleSerialCommand(const String &command) {
  if (command == "STA_STATUS") {
    emitStaStatus();
    return;
  }

  if (!command.startsWith("STA_CONFIG|")) return;
  const int firstSeparator = command.indexOf('|');
  const int secondSeparator = command.indexOf('|', firstSeparator + 1);
  if (firstSeparator < 0 || secondSeparator < 0) {
    Serial.println("{\"type\":\"wifi_config_error\",\"message\":\"Invalid configuration format\"}");
    return;
  }

  String newSSID;
  String newPassword;
  if (!decodeHex(command.substring(firstSeparator + 1, secondSeparator), newSSID) ||
      !decodeHex(command.substring(secondSeparator + 1), newPassword)) {
    Serial.println("{\"type\":\"wifi_config_error\",\"message\":\"Invalid encoded credentials\"}");
    return;
  }

  const size_t ssidBytes = newSSID.length();
  const size_t passwordBytes = newPassword.length();
  if (ssidBytes == 0 || ssidBytes > 32 ||
      (passwordBytes != 0 && (passwordBytes < 8 || passwordBytes > 63))) {
    Serial.println("{\"type\":\"wifi_config_error\",\"message\":\"SSID or password length is invalid\"}");
    return;
  }

  wifiPreferences.begin("ws-sta", false);
  wifiPreferences.putString("ssid", newSSID);
  wifiPreferences.putString("password", newPassword);
  wifiPreferences.end();

  Serial.println("{\"type\":\"wifi_config_saved\"}");
  Serial.flush();
  delay(450);
  ESP.restart();
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(40);
  delay(350);

  // Initialize the Waveshare hardware using the manufacturer's example.
  Flash_test();
  GPIO_Init();
  I2C_Init();
  RTC_Init();
  RS485_Init();
  CAN_Init();
  SD_Init();
  Bluetooth_Init();
  ETH_Init();
  DIN_Init();
  Dout_Init();

  wifiPreferences.begin("ws-sta", true);
  staSSID = wifiPreferences.getString("ssid", "");
  staPassword = wifiPreferences.getString("password", "");
  wifiPreferences.end();
  staHostname = makeDeviceHostname();

  Serial.printf("{\"type\":\"sta_ready\",\"configured\":%s}\r\n", staSSID.length() > 0 ? "true" : "false");
  if (staSSID.length() > 0) {
    WIFI_Init();
  } else {
    Serial.println("{\"type\":\"wifi_status\",\"status\":\"not_configured\"}");
  }
}

void loop() {
  while (Serial.available() > 0) {
    const char incoming = (char)Serial.read();
    if (incoming == '\n') {
      serialCommandBuffer.trim();
      if (serialCommandBuffer.length() > 0) handleSerialCommand(serialCommandBuffer);
      serialCommandBuffer = "";
    } else if (incoming != '\r' && serialCommandBuffer.length() < 420) {
      serialCommandBuffer += incoming;
    } else if (serialCommandBuffer.length() >= 420) {
      serialCommandBuffer = "";
      Serial.println("{\"type\":\"wifi_config_error\",\"message\":\"Serial command too long\"}");
    }
  }
  delay(2);
}
