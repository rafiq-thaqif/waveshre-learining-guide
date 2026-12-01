// ============================================================
//  ESP32 Dashboard  —  Waveshare ESP32-S3-POE-ETH-8DI-8DO
//  DO: TCA9554PWR I2C expander (active-LOW, addr 0x20, SDA=42 SCL=41)
//  DI: GPIO direct read (active-LOW opto, INPUT_PULLUP)
// ============================================================

#include <WiFi.h>
#include <Preferences.h>
#include <SPI.h>
#include <esp_system.h>
#include "dashboard_assets.h"
#include <ETH.h>
#include "training_dhcp.h"
#include <Wire.h>
#include <WebServer.h>
#include <WebSocketsClient.h>
#include <PubSubClient.h>
#include <ModbusMaster.h>
#include <HardwareSerial.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include "SD_MMC.h"
#include "FS.h"
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>

// ─── WebSocket bridge for cloud MQTT ─────────────────────────────
#define WSBRIDGE_RX_SIZE 1024
class WsClientBridge : public Client {
  WebSocketsClient& _ws;
  uint8_t  _buf[WSBRIDGE_RX_SIZE];
  uint32_t _head = 0, _tail = 0;
  bool     _connected = false;
  uint32_t _avail() const { return _head - _tail; }
public:
  explicit WsClientBridge(WebSocketsClient& ws) : _ws(ws) {}
  void push(const uint8_t* d, size_t n) {
    for (size_t i=0; i<n && _avail()<WSBRIDGE_RX_SIZE-1; i++)
      _buf[(_head+i)%WSBRIDGE_RX_SIZE]=d[i];
    _head+=n;
  }
  void setConnected(bool c) { _connected=c; if(!c){_head=_tail=0;} }
  int connect(IPAddress,uint16_t)   override { return (int)_connected; }
  int connect(const char*,uint16_t) override { return (int)_connected; }
  size_t write(uint8_t b) override { return write(&b,1); }
  size_t write(const uint8_t* buf,size_t sz) override { _ws.sendBIN(buf,sz); return sz; }
  int available() override { if(!_avail()) _ws.loop(); return (int)_avail(); }
  int read() override {
    unsigned long t=millis();
    while(!_avail()){_ws.loop(); if(millis()-t>3000) return -1;}
    return _buf[_tail++%WSBRIDGE_RX_SIZE];
  }
  int read(uint8_t* buf,size_t sz) override { int n=0; while((size_t)n<sz){int b=read();if(b<0)break;buf[n++]=(uint8_t)b;} return n; }
  int peek() override { if(!_avail()) _ws.loop(); return _avail()?_buf[_tail%WSBRIDGE_RX_SIZE]:-1; }
  void flush() override {}
  void stop()  override { _ws.disconnect(); setConnected(false); }
  uint8_t connected() override { return _connected; }
  operator bool() override { return _connected; }
};

// ================= NETWORK ================
bool eth_connected = false;
static TrainingDhcp trainingDhcp;
// USB-only provisioning for the training dashboard. Never echo credentials.
struct GuiSettings { uint32_t magic; char ssid[33]; char wifiPass[64]; char username[30]; char loginPass[30]; };
static bool guiValid(const GuiSettings& v);
static GuiSettings guiSettings{};
static const uint32_t GUI_MAGIC = 0x47554932;
static bool guiConfigured = false, guiFilesReady = false, guiHttpReady = false;
static String guiSerialLine;
static bool guiDiscardLine = false;
static bool guiValid(const GuiSettings& v) {
  return v.magic==GUI_MAGIC && v.ssid[32]==0 && v.wifiPass[63]==0 && v.username[29]==0 && v.loginPass[29]==0 &&
    (strlen(v.ssid)>0 || strlen(v.wifiPass)==0) && (strlen(v.wifiPass)==0 || strlen(v.wifiPass)>=8) && strlen(v.username)>0 && strlen(v.loginPass)>=8;
}
static void guiLoadSettings() {
  Preferences p; if(!p.begin("gui-setup",true)) return;
  if(p.getBytesLength("settings")==sizeof(guiSettings)) p.getBytes("settings", &guiSettings, sizeof(guiSettings));
  p.end(); guiConfigured=guiValid(guiSettings);
}
static int guiHex(char c) {
  if(c>='0' && c<='9') return c-'0'; if(c>='a' && c<='f') return c-'a'+10;
  if(c>='A' && c<='F') return c-'A'+10; return -1;
}
static bool guiDecode(const String& s,char* dest,size_t cap) {
  if(s.length()%2 || s.length()/2>=cap) return false;
  for(size_t i=0;i<s.length();i+=2){int a=guiHex(s[i]),b=guiHex(s[i+1]); if(a<0||b<0||(!a&&!b)) return false; dest[i/2]=char((a<<4)|b);}
  dest[s.length()/2]=0; return true;
}
static void guiReply(const char* type) {
  StaticJsonDocument<256> d; d["type"]=type; d["version"]="3.0.0"; serializeJson(d,Serial); Serial.println();
}
bool clearWifiCredentials();
static bool enableTrainingDhcp();
static void guiHandleLine(const String& line) {
  if(line=="GUI_STATUS") {
    StaticJsonDocument<768> d; d["type"]="gui_status"; d["version"]="3.0.0"; d["configured"]=guiConfigured; d["files"]=guiFilesReady; d["http"]=guiHttpReady;
    d["wifi"]=WiFi.status()==WL_CONNECTED; d["ip"]=WiFi.localIP().toString(); d["ethernet"]=ETH.connected() && ETH.localIP()!=IPAddress(0,0,0,0); d["ethIp"]=d["ethernet"].as<bool>()?ETH.localIP().toString():String("");
    d["directEnabled"]=trainingDhcp.active(); d["directLease"]=trainingDhcp.leased(); d["directStatus"]=trainingDhcp.status();
    serializeJson(d,Serial); Serial.println(); return;
  }
  if(line=="GUI_ETH_ON" || line=="GUI_ETH_OFF") {
    bool ok=true;
    if(line=="GUI_ETH_ON") ok=enableTrainingDhcp(); else trainingDhcp.stop();
    StaticJsonDocument<384> d; d["type"]="gui_eth"; d["version"]="3.0.0"; d["ok"]=ok;
    d["directEnabled"]=trainingDhcp.active(); d["message"]=trainingDhcp.status(); serializeJson(d,Serial); Serial.println(); return;
  }
  if(!line.startsWith("GUI_CONFIG|")) return;
  GuiSettings candidate{}; candidate.magic=GUI_MAGIC;
  char* fields[]={candidate.ssid,candidate.wifiPass,candidate.username,candidate.loginPass};
  const size_t sizes[]={sizeof(candidate.ssid),sizeof(candidate.wifiPass),sizeof(candidate.username),sizeof(candidate.loginPass)};
  int start=11;
  for(int i=0;i<4;i++) {
    int end=line.indexOf('|',start); if(i==3){if(end>=0){guiReply("gui_config_error");return;}end=line.length();}
    if(end<0 || !guiDecode(line.substring(start,end),fields[i],sizes[i])) {guiReply("gui_config_error");return;} start=end+1;
  }
  if(!guiFilesReady || !guiValid(candidate)){guiReply("gui_config_error");return;}
  trainingDhcp.stop();
  if(!clearWifiCredentials()){guiReply("gui_config_error");return;}
  Preferences p; if(!p.begin("gui-setup",false)){guiReply("gui_config_error");return;}
  size_t written=p.putBytes("settings",&candidate,sizeof(candidate)); p.end();
  if(written!=sizeof(candidate)){guiReply("gui_config_error");return;}
  guiReply("gui_config_saved"); Serial.flush(); delay(750); ESP.restart();
}
static void guiPollSerial() {
  while(Serial.available()) {
    char c=(char)Serial.read(); if(c=='\r') continue;
    if(c=='\n'){if(!guiDiscardLine)guiHandleLine(guiSerialLine); guiSerialLine="";guiDiscardLine=false;}
    else if(!guiDiscardLine){if(guiSerialLine.length()<512)guiSerialLine+=c;else{guiSerialLine="";guiDiscardLine=true;}}
  }
}

// USB-provisioned network is the fallback; dashboard changes are stored in wifi_cfg.
char wifiSsid[33] = "";       // 32-byte SSID + null terminator
char wifiPassword[64] = ""; // WPA/WPA2 passphrase: up to 63 chars + null
bool wifiCredentialsFromNvs = false;
bool wifiReconnectPending = false;
uint32_t wifiReconnectAtMs = 0;
// Keep the previous working network in RAM so a bad new password does not
// permanently lock out the gateway: revert after 60 seconds without Wi-Fi.
char previousWifiSsid[33] = "";
char previousWifiPassword[64] = "";
bool previousWifiCredentialsFromNvs = false;
bool wifiRollbackPending = false;
uint32_t wifiRollbackAtMs = 0;


void loadWifiCredentials() {
  strlcpy(wifiSsid, guiSettings.ssid, sizeof(wifiSsid));
  strlcpy(wifiPassword, guiSettings.wifiPass, sizeof(wifiPassword));
  wifiCredentialsFromNvs = false;

  Preferences prefs;
  if (!prefs.begin("wifi_cfg", true)) return;
  const bool configured = prefs.getBool("configured", false);
  if (configured) {
    String storedSsid = prefs.getString("ssid", "");
    String storedPass = prefs.getString("password", "");
    if (storedSsid.length() > 0 && storedSsid.length() <= 32 && storedPass.length() <= 63) {
      strlcpy(wifiSsid, storedSsid.c_str(), sizeof(wifiSsid));
      strlcpy(wifiPassword, storedPass.c_str(), sizeof(wifiPassword));
      wifiCredentialsFromNvs = true;
    }
  }
  prefs.end();
}

bool saveWifiCredentials(const char* newSsid, const char* newPassword) {
  Preferences prefs;
  if (!prefs.begin("wifi_cfg", false)) return false;
  // Mark the record unavailable while updating its fields. If power is lost
  // midway, boot will safely use the USB settings rather than a mixed SSID/password.
  bool ok = prefs.putBool("configured", false);
  if (ok) {
    const size_t ssidWritten = prefs.putString("ssid", newSsid);
    const size_t passWritten = prefs.putString("password", newPassword);
    ok = ssidWritten == strlen(newSsid) && passWritten == strlen(newPassword);
    if (ok) ok = prefs.putBool("configured", true);
  }
  prefs.end();
  return ok;
}

bool clearWifiCredentials() {
  Preferences prefs;
  if (!prefs.begin("wifi_cfg", false)) return false;
  bool ok = prefs.clear();
  prefs.end();
  return ok;
}

// ================= ETHERNET (W5500 on the Waveshare ESP32-S3-POE-ETH-8DI-8DO) =================
// The W5500 is an SPI chip: ETH.begin() with no arguments does NOT start it on this board.
// Pins from the Waveshare wiki. Used for direct Ethernet dashboard access.
#define ETH_PIN_INT   12
#define ETH_PIN_MOSI  13
#define ETH_PIN_MISO  14
#define ETH_PIN_SCLK  15
#define ETH_PIN_CS    16
#define ETH_PIN_RST   39
struct EthConfig {
  bool dhcp      = false;             // fixed Ethernet address for fresh training devices
  char ip[16]    = "192.168.4.178";     // Fixed training address (must be free)
  char mask[16]  = "255.255.254.0";
  char gw[16]    = "";                 // leave empty: internet stays on WiFi
} ethCfg;
bool eth_link = false;
static bool enableTrainingDhcp(){
  if(!guiConfigured || !guiHttpReady || ethCfg.dhcp || strcmp(ethCfg.ip,"192.168.4.178") || strcmp(ethCfg.mask,"255.255.254.0") || strlen(ethCfg.gw)){
    trainingDhcp.stop("Finish USB setup and restore default static Ethernet settings first"); return false;
  }
  return trainingDhcp.start();
}

// ================= DIGITAL IO =================
// DI: INPUT_PULLUP, active-LOW opto (read LOW = input ON)
// DO: TCA9554PWR at 0x20, active-LOW (EXIO low = DO ON)
//     outputState bit=1 → logical ON → write 0 to expander output register
const int inputPins[8] = {4,5,6,7,8,9,10,11};
uint8_t   outputState  = 0;          // logical: bit=1 means channel ON
#define   EXIO_ADDR  0x20

void writeOutputs() {
  // TCA9554 register 0x01 = output port. This board is active-LOW (pin low = DO ON)
  Wire.beginTransmission(EXIO_ADDR);
  Wire.write((uint8_t)0x01);
  Wire.write((uint8_t)~outputState);   // invert for active-LOW outputs
  Wire.endTransmission();
}

void initOutputs() {
  // Preload the active-low output latch to OFF before enabling outputs.
  outputState=0; writeOutputs();
  Wire.beginTransmission(EXIO_ADDR);
  Wire.write((uint8_t)0x03);           // configuration register
  Wire.write((uint8_t)0x00);           // 0 = output
  Wire.endTransmission();
  Wire.beginTransmission(EXIO_ADDR);
  Wire.write((uint8_t)0x02);           // polarity inversion register
  Wire.write((uint8_t)0x00);           // no inversion
  Wire.endTransmission();
  outputState = 0;
  writeOutputs();                      // all DO OFF
}

// ================= DECLARATIONS NEEDED BY setOutput() =================
struct PinConfig {
  char     topic[50];
  uint32_t pubIntervalMs;   // 0 = on-change only, >0 = periodic heartbeat
};
PinConfig inputConfig[8];
PinConfig outputConfig[8];
char deviceName[30] = "esp32";

WiFiClient       tcpClient;
WiFiClientSecure mqttTlsClient;
WebSocketsClient wsClient;
WsClientBridge   wsBridge(wsClient);
PubSubClient     mqtt(tcpClient);

SemaphoreHandle_t ioMutex = NULL;

void setOutput(int ch, bool state) {
  if (ch<0||ch>7) return;
  if (ioMutex) xSemaphoreTake(ioMutex, portMAX_DELAY);
  bool cur = (outputState>>ch)&1;
  if (cur != state) {
    if (state) outputState |=  (1<<ch);
    else       outputState &= ~(1<<ch);
    writeOutputs();
    // publish DO state change if topic configured
    if (strlen(outputConfig[ch].topic)>0 && mqtt.connected())
      mqtt.publish(outputConfig[ch].topic, state?"1":"0");
  }
  if (ioMutex) xSemaphoreGive(ioMutex);
}

// ================= CONFIG STRUCTS =================
struct MqttConfig {
  char mode[8];
  char proto[8];
  char host[100];
  int  port;
  char path[40];
} mqttCfg;

// ================= RS485 =================
struct RS485Config {
  int  baud              = 9600;
  char parity[8]         = "None";
  int  stopBits          = 1;
  int  dataBits          = 8;
  char addr[8]           = "1";
  int  pollIntervalMs    = 500;    // ms between register polls (user-configurable)
  int  publishInterval   = 1000;  // ms between MQTT publishes per register
} rs485Config;

#define RS485_RX 18
#define RS485_TX 17
#define RS485_DE 21

HardwareSerial RS485Serial(1);
ModbusMaster   modbusNode;

#define MAX_RS485_REGS 16

struct RS485Register {
  char     name[32];
  uint8_t  fc;
  uint16_t addr;
  uint8_t  dt;           // 0=uint16, 1=int16, 2=float32, 3=scaled
  float    scale;
  char     mqttTopic[64];
  bool     wr;
  bool     en;
  // runtime (not saved)
  float    lastVal;
  bool     lastOk;
  unsigned long lastPublishMs;
};

RS485Register rs485Regs[MAX_RS485_REGS];
int           rs485RegCount        = 0;
bool          rs485Initialized     = false;
bool          rs485DeviceConnected = false;

SemaphoreHandle_t rs485Mutex      = NULL;
TaskHandle_t      rs485TaskHandle = NULL;

// ─── Fast connectivity check: separate from user poll rate ───────
// Runs internally every 2 s regardless of pollIntervalMs.
// Polls the first enabled register only to confirm device presence.
unsigned long rs485LastCheckMs = 0;
#define RS485_CHECK_INTERVAL_MS 2000

// ================= DO LOGIC RULES =================
// Each rule has:  doIdx (0-7), enabled, conditions[]
// Condition: diIdx(0-7), state(0=OFF,1=ON), op(0=first/IF, 1=AND, 2=OR)
#define MAX_DO_RULES  16
#define MAX_RULE_COND  8

struct RuleCond {
  uint8_t diIdx;  // 0-7
  uint8_t state;  // 0=OFF, 1=ON
  uint8_t op;     // 0=IF(first), 1=AND, 2=OR
};

struct DoRule {
  uint8_t  doIdx;
  bool     enabled;
  int      condCount;
  RuleCond conds[MAX_RULE_COND];
};

DoRule doRules[MAX_DO_RULES];
int    doRuleCount = 0;

// ================= diCurrentlyOn needed by evaluateDoRules() =================
bool diCurrentlyOn[8] = {false};

// Evaluate all enabled rules against current DI states
// Called from the DI scan after any state change
void evaluateDoRules() {
  for (int r=0; r<doRuleCount; r++) {
    DoRule& rule = doRules[r];
    if (!rule.enabled || rule.condCount==0) continue;
    // Evaluate left-to-right with AND/OR precedence (simple linear evaluation)
    bool result = (diCurrentlyOn[rule.conds[0].diIdx] ? 1:0) == rule.conds[0].state;
    for (int c=1; c<rule.condCount; c++) {
      bool cv = (diCurrentlyOn[rule.conds[c].diIdx] ? 1:0) == rule.conds[c].state;
      if (rule.conds[c].op==1) result = result && cv;  // AND
      else                     result = result || cv;  // OR
    }
    setOutput(rule.doIdx, result);
  }
}

void loadDoRules() {
  doRuleCount = 0;
  if (!LittleFS.exists(F("/do_rules.json"))) return;
  File f = LittleFS.open(F("/do_rules.json"),"r"); if(!f) return;
  StaticJsonDocument<4096> doc;
  if (deserializeJson(doc,f)){f.close();return;}
  f.close();
  for (JsonObject obj : doc.as<JsonArray>()) {
    if (doRuleCount>=MAX_DO_RULES) break;
    DoRule& rule = doRules[doRuleCount];
    rule.doIdx    = obj["doIdx"]   | 0;
    rule.enabled  = obj["enabled"] | false;
    rule.condCount = 0;
    for (JsonObject c : obj["conds"].as<JsonArray>()) {
      if (rule.condCount>=MAX_RULE_COND) break;
      rule.conds[rule.condCount].diIdx = c["diIdx"] | 0;
      rule.conds[rule.condCount].state = c["state"] | 1;
      rule.conds[rule.condCount].op    = c["op"]    | 0;
      rule.condCount++;
    }
    doRuleCount++;
  }
}

void saveDoRules() {
  StaticJsonDocument<4096> doc;
  JsonArray arr = doc.to<JsonArray>();
  for (int i=0; i<doRuleCount; i++) {
    DoRule& rule = doRules[i];
    JsonObject obj = arr.createNestedObject();
    obj["doIdx"]   = rule.doIdx;
    obj["enabled"] = rule.enabled;
    JsonArray ca   = obj.createNestedArray("conds");
    for (int c=0; c<rule.condCount; c++) {
      JsonObject co = ca.createNestedObject();
      co["diIdx"] = rule.conds[c].diIdx;
      co["state"] = rule.conds[c].state;
      co["op"]    = rule.conds[c].op;
    }
  }
  File f = LittleFS.open(F("/do_rules.json"),"w"); if(!f) return;
  serializeJson(doc,f); f.close();
}

// ================= MACHINE STATE =================
#define MACHINE_STATE_TOPIC "esp32/machine/state"
uint8_t machineStateIdx = 1;
const char* MACHINE_LABELS[] = {"UNKNOWN","RUNNING","STOPPED"};

// ================= METRICS =================
unsigned long triggerCount[8]  = {0};
unsigned long totalOnTimeMs[8] = {0};
unsigned long lastOnStartMs[8] = {0};
unsigned long cycleStartMs     = 0;
unsigned long lastCycleTimeMs  = 0;
bool          cycleActive      = false;
unsigned long rejectCount      = 0;
unsigned long runtimeMs        = 0;
unsigned long downtimeMs       = 0;
unsigned long lastMetricTickMs = 0;
unsigned long lastMetricAccMs  = 0;
unsigned long lastMetricsSaveMs= 0;
float         customEffPct     = -1.0f;

// ================= DI DEBOUNCE =================
#define DEBOUNCE_MS 10
int           lastRawState[8];
unsigned long debounceTimer[8];

// ================= TIMING =================
unsigned long lastDiScanMs = 0;

// ── Per-topic heartbeat timers (DI/DO) ────────────────────────────
unsigned long diLastPubMs[8] = {0};
unsigned long doLastPubMs[8] = {0};

// ================= WEB SERVER / MQTT =================
WebServer        server(80);
unsigned long    lastMqttRetry     = 0;
const unsigned long mqttRetryInterval = 5000;

// ================= SESSION =================
struct DashboardSession { char token[33]; uint32_t lastSeen; };
static DashboardSession sessions[4] = {};
static const uint32_t SESSION_IDLE_MS = 30UL * 60UL * 1000UL;

// ================= TELEGRAM =================
struct TelegramConfig {
  char botToken[128];
  char chatId[24];
  bool enabled;
  int  rejectThreshold;
} tgConfig;

WiFiClientSecure     tgSecureClient;
UniversalTelegramBot tgBot("", tgSecureClient);
bool                 tgInitialized = false;

QueueHandle_t   tgOutQueue   = NULL;
TaskHandle_t    tgTaskHandle = NULL;
volatile bool   tgResetMetricsFlag = false;
const unsigned long TG_POLL_MS = 2500;

// ================= USER ACCOUNTS =================
struct UserAccount { char username[30]; char password[30]; };
UserAccount users[10];
int userCount = 0;

// ================= SD CARD =================
#define SD_CLK  48
#define SD_CMD  47
#define SD_D0   45
#define NET_SCS 16

bool          sdMounted            = false;
int           sdLogIntervalSec     = 60;
bool          sdLogEnabled         = true;
unsigned long lastSdLogMs          = 0;
char          currentLogFile[40]   = "";
unsigned long logRotateIntervalSec = 3600;
unsigned long logFileStartMs       = 0;

// ===========================================================
//  HELPERS
// ===========================================================
static String fmtMsBot(unsigned long ms) {
  unsigned long s=ms/1000,m=s/60,h=m/60;
  char buf[12]; snprintf(buf,sizeof(buf),"%02lu:%02lu:%02lu",h,m%60,s%60);
  return String(buf);
}

unsigned long getOnTime(int ch) {
  unsigned long t=totalOnTimeMs[ch];
  if(diCurrentlyOn[ch]) t+=millis()-lastOnStartMs[ch];
  return t;
}

// ===========================================================
//  TELEGRAM
// ===========================================================
void loadTelegramConfig() {
  memset(&tgConfig,0,sizeof(tgConfig)); tgConfig.rejectThreshold=10;
  if (!LittleFS.exists(F("/telegram.json"))) return;
  File f=LittleFS.open(F("/telegram.json"),"r"); if(!f) return;
  StaticJsonDocument<384> doc;
  if (!deserializeJson(doc,f)){
    strlcpy(tgConfig.botToken, doc["botToken"]|"", sizeof(tgConfig.botToken));
    strlcpy(tgConfig.chatId,   doc["chatId"]  |"", sizeof(tgConfig.chatId));
    tgConfig.enabled         = doc["enabled"]         | false;
    tgConfig.rejectThreshold = doc["rejectThreshold"] | 10;
  }
  f.close();
}
void saveTelegramConfig() {
  StaticJsonDocument<384> doc;
  doc["botToken"]=tgConfig.botToken; doc["chatId"]=tgConfig.chatId;
  doc["enabled"]=tgConfig.enabled; doc["rejectThreshold"]=tgConfig.rejectThreshold;
  File f=LittleFS.open(F("/telegram.json"),"w"); if(!f) return;
  serializeJson(doc,f); f.close();
}
void initTelegramBot() {
  tgInitialized=false;
  if (strlen(tgConfig.botToken)<10) return;
  tgSecureClient.setInsecure(); tgSecureClient.setTimeout(8);
  tgBot=UniversalTelegramBot(tgConfig.botToken,tgSecureClient);
  tgInitialized=true;
}
void tgSend(const String& msg) {
  if (!tgInitialized||!tgConfig.enabled) return;
  if (!strlen(tgConfig.chatId)||tgOutQueue==NULL) return;
  char buf[256]={0}; msg.substring(0,254).toCharArray(buf,sizeof(buf));
  xQueueSend(tgOutQueue,buf,pdMS_TO_TICKS(0));
}

String buildStatusMsg() {
  char buf[512]; int p=0;
  String ip=eth_connected?ETH.localIP().toString():WiFi.localIP().toString();
  p+=snprintf(buf+p,sizeof(buf)-p,"*Status*\nMachine: *%s*\nIP: `%s`\n\n*Inputs:*\n",
    MACHINE_LABELS[machineStateIdx],ip.c_str());
  for(int i=0;i<8;i++) p+=snprintf(buf+p,sizeof(buf)-p,"DI%d: %s\n",i+1,diCurrentlyOn[i]?"ON":"OFF");
  p+=snprintf(buf+p,sizeof(buf)-p,"\n*Outputs:*\n");
  for(int i=0;i<8;i++) p+=snprintf(buf+p,sizeof(buf)-p,"DO%d: %s\n",i+1,((outputState>>i)&1)?"ON":"OFF");
  return String(buf);
}
String buildMetricsMsg() {
  unsigned long now=millis(),rt=runtimeMs,dt=downtimeMs;
  if(machineStateIdx==1) rt+=now-lastMetricTickMs;
  else if(machineStateIdx==2) dt+=now-lastMetricTickMs;
  float eff=(rt+dt>0)?(float)rt/(float)(rt+dt)*100.0f:0;
  char buf[256];
  snprintf(buf,sizeof(buf),"*Metrics*\nRuntime: `%s`\nDowntime: `%s`\nCycle: `%s`\nRejects: `%lu`\nEfficiency: `%.1f%%`",
    fmtMsBot(rt).c_str(),fmtMsBot(dt).c_str(),
    lastCycleTimeMs>0?(String(lastCycleTimeMs/1000.0,2)+" s").c_str():"--",rejectCount,eff);
  return String(buf);
}
String buildHealthMsg() {
  unsigned long upS=millis()/1000,upM=upS/60,upH=upM/60,upD=upH/24;
  char up[32],buf[256];
  if(upD>0) snprintf(up,sizeof(up),"%lud %02lu:%02lu:%02lu",upD,upH%24,upM%60,upS%60);
  else       snprintf(up,sizeof(up),"%02lu:%02lu:%02lu",upH,upM%60,upS%60);
  snprintf(buf,sizeof(buf),"*Health*\nTemp: `%.1f C`\nHeap: `%lu KB`\nNet: `%s`\nCPU: `%u MHz`\nUp: `%s`",
    temperatureRead(),(unsigned long)(ESP.getFreeHeap()/1024),
    eth_connected?"Ethernet":(String(WiFi.RSSI())+" dBm").c_str(),getCpuFrequencyMhz(),up);
  return String(buf);
}

void handleTelegramMessage(const telegramMessage& m) {
  if (strlen(tgConfig.chatId)>0 && m.chat_id!=String(tgConfig.chatId)){
    tgBot.sendMessage(m.chat_id,"Unauthorized.",""); return;
  }
  String text=m.text; text.trim();
  if(text=="/help"){
    tgBot.sendMessage(m.chat_id,
      "*ESP32 Bot Commands*\n\n"
      "/status — DI/DO states\n/metrics — Runtime, downtime, rejects\n"
      "/health — Temp, heap, WiFi, uptime\n"
      "/do on N — Turn DO N ON (1-8)\n/do off N — Turn DO N OFF (1-8)\n"
      "/resetmetrics — Reset all counters\n/help — Show this menu","Markdown");
  }
  else if(text=="/status")  tgBot.sendMessage(m.chat_id,buildStatusMsg(),"Markdown");
  else if(text=="/metrics") tgBot.sendMessage(m.chat_id,buildMetricsMsg(),"Markdown");
  else if(text=="/health")  tgBot.sendMessage(m.chat_id,buildHealthMsg(),"Markdown");
  else if(text.startsWith("/do ")){
    String sub=text.substring(4); sub.trim();
    bool on=false; int ch=-1;
    if(sub.startsWith("on "))      {on=true;  ch=sub.substring(3).toInt()-1;}
    else if(sub.startsWith("off ")){on=false; ch=sub.substring(4).toInt()-1;}
    if(ch>=0&&ch<=7){setOutput(ch,on); tgBot.sendMessage(m.chat_id,"DO"+String(ch+1)+" turned "+(on?"ON":"OFF"),"");}
    else tgBot.sendMessage(m.chat_id,"Usage: /do on N  or  /do off N  (N=1-8)","");
  }
  else if(text=="/resetmetrics"){ tgResetMetricsFlag=true; tgBot.sendMessage(m.chat_id,"Reset requested.",""); }
  else tgBot.sendMessage(m.chat_id,"Unknown command. Send /help for the list.","");
}

void telegramTask(void* pv) {
  for(;;){
    vTaskDelay(pdMS_TO_TICKS(TG_POLL_MS));
    if(!tgInitialized||!tgConfig.enabled) continue;
    if(WiFi.status()!=WL_CONNECTED&&!eth_connected) continue;
    char outMsg[256];
    if(xQueueReceive(tgOutQueue,outMsg,0)==pdTRUE){ tgBot.sendMessage(tgConfig.chatId,outMsg,"Markdown"); continue; }
    int n=tgBot.getUpdates(tgBot.last_message_received+1);
    for(int i=0;i<n;i++) handleTelegramMessage(tgBot.messages[i]);
  }
}

// ===========================================================
//  MACHINE STATE
// ===========================================================
void setMachineState(uint8_t idx) {
  if(machineStateIdx==idx) return;
  machineStateIdx=idx;
  if(idx==1) tgSend(F("Machine: *RUNNING*"));
  else if(idx==2) tgSend(F("Machine: *STOPPED*"));
}
void autoUpdateMachineState(int ch, int state) {
  if(ch==0&&state==0){ setMachineState(machineStateIdx==1?2:1); return; }
  if(ch==1&&state==1){ setMachineState(1); return; }
  if(ch==2&&state==1){ setMachineState(2); return; }
}

// ===========================================================
//  METRICS PERSIST
// ===========================================================
void saveMetrics() {
  StaticJsonDocument<576> doc;
  doc["rejects"]=rejectCount; doc["runtime"]=runtimeMs; doc["downtime"]=downtimeMs;
  doc["machineState"]=machineStateIdx; doc["customEff"]=customEffPct;
  JsonArray tc=doc.createNestedArray("tc"), ot=doc.createNestedArray("ot");
  for(int i=0;i<8;i++){tc.add(triggerCount[i]); ot.add(totalOnTimeMs[i]);}
  File f=LittleFS.open(F("/metrics.json"),"w"); if(f){serializeJson(doc,f);f.close();}
}
void loadMetrics() {
  if(!LittleFS.exists(F("/metrics.json"))) return;
  File f=LittleFS.open(F("/metrics.json"),"r"); if(!f) return;
  StaticJsonDocument<576> doc;
  if(!deserializeJson(doc,f)){
    rejectCount=doc["rejects"]|(unsigned long)0; runtimeMs=doc["runtime"]|(unsigned long)0;
    downtimeMs=doc["downtime"]|(unsigned long)0; machineStateIdx=doc["machineState"]|(uint8_t)1;
    customEffPct=doc["customEff"]|-1.0f;
    for(int i=0;i<8;i++){triggerCount[i]=doc["tc"][i]|(unsigned long)0; totalOnTimeMs[i]=doc["ot"][i]|(unsigned long)0;}
  }
  f.close();
}

// ===========================================================
//  SD CARD
// ===========================================================
void getLogFilename(char* buf,size_t len) {
  struct tm t;
  if(getLocalTime(&t,200)) snprintf(buf,len,"/log_%04d%02d%02d_%02d%02d.csv",t.tm_year+1900,t.tm_mon+1,t.tm_mday,t.tm_hour,t.tm_min);
  else snprintf(buf,len,"/log_boot_%luh.csv",millis()/3600000UL);
}
void ensureLogHeader() {
  if(currentLogFile[0]=='\0'||SD_MMC.exists(currentLogFile)) return;
  File f=SD_MMC.open(currentLogFile,FILE_WRITE);
  if(f){f.println(F("millis,state,runtime_ms,downtime_ms,cycle_ms,rejects,eff_pct,di1_cnt,di2_cnt,di3_cnt,di4_cnt,di5_cnt,di6_cnt,di7_cnt,di8_cnt"));f.close();}
}
void initLogFile() {
  getLogFilename(currentLogFile,sizeof(currentLogFile));
  logFileStartMs=millis(); ensureLogHeader();
}
void publishSDInfo() {
  if(!mqtt.connected()) return;
  StaticJsonDocument<128> doc; doc["mounted"]=sdMounted; doc["logFile"]=currentLogFile;
  if(sdMounted) doc["freeMB"]=(uint32_t)((SD_MMC.cardSize()-SD_MMC.usedBytes())/(1024*1024));
  String out; serializeJson(doc,out); mqtt.publish("esp32/sd/info",out.c_str());
}
void sdLogRow() {
  if(!sdMounted||currentLogFile[0]=='\0') return;
  ensureLogHeader();
  File f=SD_MMC.open(currentLogFile,FILE_APPEND); if(!f) return;
  unsigned long now=millis(),rt=runtimeMs,dt=downtimeMs;
  if(machineStateIdx==1) rt+=now-lastMetricTickMs;
  else if(machineStateIdx==2) dt+=now-lastMetricTickMs;
  float eff=(customEffPct>=0.0f)?customEffPct:((rt+dt>0)?((float)rt/(float)(rt+dt))*100.0f:0.0f);
  char row[320]; int p=0;
  p+=snprintf(row+p,sizeof(row)-p,"%lu,%s,%lu,%lu,%lu,%lu,%.1f",now,MACHINE_LABELS[machineStateIdx],rt,dt,lastCycleTimeMs,rejectCount,eff);
  for(int i=0;i<8;i++) p+=snprintf(row+p,sizeof(row)-p,",%lu",triggerCount[i]);
  f.println(row); f.close(); publishSDInfo();
}

// ===========================================================
//  CONFIG LOAD / SAVE
// ===========================================================
void loadConfig() {
  // Defaults
  strlcpy(mqttCfg.mode,"local",sizeof(mqttCfg.mode));
  strlcpy(mqttCfg.proto,"tcp",sizeof(mqttCfg.proto));
  mqttCfg.host[0]=0;
  mqttCfg.port=1883; mqttCfg.path[0]=0;
  for(int i=0;i<8;i++){inputConfig[i].pubIntervalMs=0; outputConfig[i].pubIntervalMs=0;}

  if(!LittleFS.exists(F("/config.json"))) return;
  File f=LittleFS.open(F("/config.json"),"r"); if(!f) return;
  StaticJsonDocument<4096> doc;
  if(deserializeJson(doc,f)){f.close();return;} f.close();
  strlcpy(deviceName,doc["deviceName"]|"esp32",sizeof(deviceName));
  strlcpy(mqttCfg.mode, doc["mqttMode"] |"local",sizeof(mqttCfg.mode));
  strlcpy(mqttCfg.proto,doc["mqttProto"]|"tcp",  sizeof(mqttCfg.proto));
  strlcpy(mqttCfg.host, doc["mqttHost"] |"",     sizeof(mqttCfg.host));
  mqttCfg.port=doc["mqttPort"]|1883;
  strlcpy(mqttCfg.path, doc["mqttPath"] |"",sizeof(mqttCfg.path));

  for(int i=0;i<8;i++){
    strlcpy(inputConfig[i].topic,  doc["inputs"][i]  |"",50);
    strlcpy(outputConfig[i].topic, doc["outputs"][i] |"",50);
    inputConfig[i].pubIntervalMs  = doc["inputPubMs"][i]  | (uint32_t)0;
    outputConfig[i].pubIntervalMs = doc["outputPubMs"][i] | (uint32_t)0;
  }

  rs485Config.baud           = doc["rs485"]["baud"]          |9600;
  rs485Config.stopBits       = doc["rs485"]["stopBits"]       |1;
  rs485Config.dataBits       = doc["rs485"]["dataBits"]       |8;
  rs485Config.pollIntervalMs = doc["rs485"]["pollIntervalMs"] |500;
  rs485Config.publishInterval= doc["rs485"]["publishInterval"]|1000;
  strlcpy(rs485Config.parity,doc["rs485"]["parity"]|"None",sizeof(rs485Config.parity));
  strlcpy(rs485Config.addr,  doc["rs485"]["addr"]  |"1",   sizeof(rs485Config.addr));
  sdLogIntervalSec     = doc["sdLogInterval"]      |60;
  sdLogEnabled         = doc["sdLogEnabled"]        |true;
  logRotateIntervalSec = doc["sdLogRotateInterval"] |3600UL;


}

void saveConfig() {
  StaticJsonDocument<3072> doc;
  doc["deviceName"]=deviceName; doc["mqttMode"]=mqttCfg.mode;
  doc["mqttProto"]=mqttCfg.proto; doc["mqttHost"]=mqttCfg.host;
  doc["mqttPort"]=mqttCfg.port; doc["mqttPath"]=mqttCfg.path;
  for(int i=0;i<8;i++){
    doc["inputs"][i]=inputConfig[i].topic; doc["outputs"][i]=outputConfig[i].topic;
    doc["inputPubMs"][i]=inputConfig[i].pubIntervalMs;
    doc["outputPubMs"][i]=outputConfig[i].pubIntervalMs;
  }
  JsonObject rs=doc.createNestedObject("rs485");
  rs["baud"]=rs485Config.baud; rs["parity"]=rs485Config.parity;
  rs["stopBits"]=rs485Config.stopBits; rs["dataBits"]=rs485Config.dataBits;
  rs["addr"]=rs485Config.addr;
  rs["pollIntervalMs"]=rs485Config.pollIntervalMs;
  rs["publishInterval"]=rs485Config.publishInterval;
  doc["sdLogInterval"]=sdLogIntervalSec; doc["sdLogEnabled"]=sdLogEnabled;
  doc["sdLogRotateInterval"]=logRotateIntervalSec;
  File f=LittleFS.open(F("/config.json"),"w"); if(!f) return;
  serializeJson(doc,f); f.close();
}

// ===========================================================
//  RS485 REGISTER PERSIST
// ===========================================================
void loadRS485Regs() {
  rs485RegCount=0;
  if(!LittleFS.exists(F("/rs485_regs.json"))) return;
  File f=LittleFS.open(F("/rs485_regs.json"),"r"); if(!f) return;
  StaticJsonDocument<4096> doc;
  if(deserializeJson(doc,f)){f.close();return;} f.close();
  for(JsonObject obj:doc.as<JsonArray>()){
    if(rs485RegCount>=MAX_RS485_REGS) break;
    RS485Register& r=rs485Regs[rs485RegCount];
    strlcpy(r.name,     obj["name"]     |"Reg",sizeof(r.name));
    strlcpy(r.mqttTopic,obj["mqttTopic"]|"",   sizeof(r.mqttTopic));
    r.fc=obj["fc"]|3; r.addr=obj["addr"]|0; r.dt=obj["dt"]|0;
    r.scale=obj["scale"]|1.0f; r.wr=obj["wr"]|false; r.en=obj["en"]|true;
    r.lastOk=false; r.lastVal=0.0f; r.lastPublishMs=0;
    rs485RegCount++;
  }
}
void saveRS485Regs() {
  StaticJsonDocument<4096> doc;
  JsonArray arr=doc.to<JsonArray>();
  for(int i=0;i<rs485RegCount;i++){
    RS485Register& r=rs485Regs[i];
    JsonObject obj=arr.createNestedObject();
    obj["name"]=r.name; obj["fc"]=r.fc; obj["addr"]=r.addr;
    obj["dt"]=r.dt; obj["scale"]=r.scale; obj["mqttTopic"]=r.mqttTopic;
    obj["wr"]=r.wr; obj["en"]=r.en;
  }
  File f=LittleFS.open(F("/rs485_regs.json"),"w"); if(!f) return;
  serializeJson(doc,f); f.close();
}

// ===========================================================
//  RS485 INIT + TASK
// ===========================================================
void rs485PreTx()  { digitalWrite(RS485_DE,HIGH); }
void rs485PostTx() { digitalWrite(RS485_DE,LOW);  }

uint32_t buildSerialConfig() {
  int db=rs485Config.dataBits,sb=rs485Config.stopBits; char p=rs485Config.parity[0];
  if(db==8){if(p=='N')return sb==2?SERIAL_8N2:SERIAL_8N1; if(p=='E')return sb==2?SERIAL_8E2:SERIAL_8E1; if(p=='O')return sb==2?SERIAL_8O2:SERIAL_8O1;}
  if(db==7){if(p=='N')return SERIAL_7N1; if(p=='E')return SERIAL_7E1; if(p=='O')return SERIAL_7O1;}
  return SERIAL_8N1;
}

void initRS485() {
  RS485Serial.end();
  RS485Serial.begin(rs485Config.baud,buildSerialConfig(),RS485_RX,RS485_TX);
  int sa=String(rs485Config.addr).toInt(); if(sa<1||sa>247) sa=1;
  modbusNode.begin((uint8_t)sa,RS485Serial);
  modbusNode.preTransmission(rs485PreTx);
  modbusNode.postTransmission(rs485PostTx);
  rs485Initialized=true; rs485DeviceConnected=false;
  Serial.printf("RS485: %d baud %s slave %d poll %dms publish %dms\n",
    rs485Config.baud,rs485Config.parity,sa,rs485Config.pollIntervalMs,rs485Config.publishInterval);
}

// Poll a single register and update its live value.
// Returns true on Modbus success.
bool pollRS485Reg(int idx) {
  if(idx<0||idx>=rs485RegCount) return false;
  RS485Register& r=rs485Regs[idx];
  if(!r.en) return false;
  uint8_t result=ModbusMaster::ku8MBInvalidCRC;
  switch(r.fc){
    case 1: result=modbusNode.readCoils(r.addr,1); break;
    case 2: result=modbusNode.readDiscreteInputs(r.addr,1); break;
    case 3: result=modbusNode.readHoldingRegisters(r.addr,r.dt==2?2:1); break;
    case 4: result=modbusNode.readInputRegisters(r.addr,r.dt==2?2:1); break;
  }
  if(result==ModbusMaster::ku8MBSuccess){
    r.lastOk=true;
    if(r.fc==1||r.fc==2){
      r.lastVal=(float)(modbusNode.getResponseBuffer(0)&0x01);
    } else {
      switch(r.dt){
        case 0: r.lastVal=(float)(uint16_t)modbusNode.getResponseBuffer(0); break;
        case 1: r.lastVal=(float)(int16_t) modbusNode.getResponseBuffer(0); break;
        case 2:{uint16_t hi=modbusNode.getResponseBuffer(0),lo=modbusNode.getResponseBuffer(1);uint32_t raw=((uint32_t)hi<<16)|lo;memcpy(&r.lastVal,&raw,sizeof(float));break;}
        case 3: r.lastVal=(float)(uint16_t)modbusNode.getResponseBuffer(0)*r.scale; break;
        default: r.lastVal=(float)modbusNode.getResponseBuffer(0); break;
      }
    }
    // MQTT publish — independent of poll rate
    unsigned long now=millis();
    if(strlen(r.mqttTopic)>0 && mqtt.connected() &&
       (now-r.lastPublishMs>=(unsigned long)rs485Config.publishInterval)){
      char vs[32];
      if(r.fc==1||r.fc==2) snprintf(vs,sizeof(vs),"%d",(int)r.lastVal);
      else if(r.dt==0||r.dt==1) snprintf(vs,sizeof(vs),"%d",(int)r.lastVal);
      else snprintf(vs,sizeof(vs),"%.6g",r.lastVal);
      mqtt.publish(r.mqttTopic,vs);
      r.lastPublishMs=now;
    }
    return true;
  } else {
    r.lastOk=false;
    Serial.printf("Modbus err reg[%d] fc=%d addr=%d: 0x%02X\n",idx,r.fc,r.addr,result);
    return false;
  }
}

// RS485 task: normal polling at user-configured pollIntervalMs,
//             fast connectivity check at RS485_CHECK_INTERVAL_MS.
void rs485Task(void* pv) {
  vTaskDelay(pdMS_TO_TICKS(3000));
  int pollIdx=0;
  unsigned long lastPollMs=0;
  for(;;){
    vTaskDelay(pdMS_TO_TICKS(50));          // 50 ms base tick
    if(!rs485Initialized||rs485RegCount==0) continue;
    unsigned long now=millis();

    // Fast device-connected check (always runs at RS485_CHECK_INTERVAL_MS)
    if(now-rs485LastCheckMs>=RS485_CHECK_INTERVAL_MS){
      rs485LastCheckMs=now;
      // Find first enabled register and quick-poll it
      for(int i=0;i<rs485RegCount;i++){
        if(!rs485Regs[i].en) continue;
        if(xSemaphoreTake(rs485Mutex,pdMS_TO_TICKS(200))==pdTRUE){
          bool ok=pollRS485Reg(i);
          rs485DeviceConnected=ok;
          if(!ok){
            bool anyOk=false;
            for(int k=0;k<rs485RegCount;k++) if(rs485Regs[k].en&&rs485Regs[k].lastOk) anyOk=true;
            rs485DeviceConnected=anyOk;
          }
          xSemaphoreGive(rs485Mutex);
        }
        break;  // only first enabled register for the connectivity check
      }
    }

    // Normal polling at user-configured rate
    if(now-lastPollMs < (unsigned long)max(rs485Config.pollIntervalMs,50)) continue;
    lastPollMs=now;
    int tries=0;
    do{ pollIdx=(pollIdx+1)%rs485RegCount; tries++; }
    while(!rs485Regs[pollIdx].en && tries<rs485RegCount);
    if(!rs485Regs[pollIdx].en) continue;
    if(xSemaphoreTake(rs485Mutex,pdMS_TO_TICKS(300))==pdTRUE){
      bool ok=pollRS485Reg(pollIdx);
      // Update global connected flag
      if(ok) rs485DeviceConnected=true;
      else {
        bool anyOk=false;
        for(int k=0;k<rs485RegCount;k++) if(rs485Regs[k].en&&rs485Regs[k].lastOk) anyOk=true;
        rs485DeviceConnected=anyOk;
      }
      xSemaphoreGive(rs485Mutex);
    }
  }
}

// ===========================================================
//  USER MANAGEMENT + AUTH
// ===========================================================
void loadUsers() {
  userCount=0;
  if(!guiConfigured) return;
  strlcpy(users[0].username,guiSettings.username,sizeof(users[0].username));
  strlcpy(users[0].password,guiSettings.loginPass,sizeof(users[0].password));
  userCount=1;
}
bool checkCredentials(const String& u,const String& p){
  for(int i=0;i<userCount;i++) if(strcmp(users[i].username,u.c_str())==0&&strcmp(users[i].password,p.c_str())==0) return true;
  return false;
}
void generateToken(char* buf){ for(int i=0;i<32;i++){unsigned r=esp_random()&15;buf[i]=r<10?'0'+r:'a'+r-10;} buf[32]='\0'; }
// Cookie names are matched exactly; sessions belong to each browser/IP origin.
static int sessionIndex(bool touch) {
  String cookies=server.header("Cookie");
  String token;
  int start=0;
  while(start<(int)cookies.length()) {
    int end=cookies.indexOf(';',start); if(end<0) end=cookies.length();
    String part=cookies.substring(start,end); part.trim();
    if(part.startsWith("session=")){ token=part.substring(8); break; }
    start=end+1;
  }
  if(token.length()!=32) return -1;
  uint32_t now=millis();
  for(int i=0;i<4;i++) {
    if(!sessions[i].token[0]) continue;
    if(now-sessions[i].lastSeen>=SESSION_IDLE_MS){sessions[i].token[0]=0;continue;}
    if(token==sessions[i].token){if(touch)sessions[i].lastSeen=now;return i;}
  }
  return -1;
}
static int newSession() {
  int slot=sessionIndex(false); uint32_t now=millis();
  if(slot<0) for(int i=0;i<4;i++) if(!sessions[i].token[0] || now-sessions[i].lastSeen>=SESSION_IDLE_MS){slot=i;break;}
  if(slot<0){slot=0;for(int i=1;i<4;i++)if(now-sessions[i].lastSeen>now-sessions[slot].lastSeen)slot=i;}
  generateToken(sessions[slot].token);sessions[slot].lastSeen=now;return slot;
}
bool isAuthenticated(){return sessionIndex(true)>=0;}
bool requireAuth(){ if(!isAuthenticated()){server.sendHeader(F("Location"),F("/login"));server.send(302);return false;} return true; }
void serveStatic(const char* path,const char* mime,bool noCache=false){
  File f=LittleFS.open(path,"r"); if(!f){server.send(404,F("text/plain"),F("Not Found"));return;}
  if(!noCache) server.sendHeader(F("Cache-Control"),F("public, max-age=86400"));
  server.streamFile(f,mime); f.close();
}

// ===========================================================
//  MQTT TRANSPORT
// ===========================================================
void applyMqttTransport(){
  mqtt.disconnect(); wsBridge.setConnected(false); wsClient.disconnect();
  if(mqttCfg.host[0]=='\0') return;                              // no broker configured yet
  if(strcmp(mqttCfg.mode,"cloud")==0){
    mqtt.setClient(wsBridge);
    if(strcmp(mqttCfg.proto,"wss")==0) wsClient.beginSSL(mqttCfg.host,mqttCfg.port,mqttCfg.path,"","mqtt");
    else wsClient.begin(mqttCfg.host,mqttCfg.port,mqttCfg.path,"mqtt");
    wsClient.onEvent(wsEventHandler); wsClient.setReconnectInterval(5000);
  } else {
    if(strcmp(mqttCfg.proto,"ssl")==0){mqttTlsClient.setInsecure();mqtt.setClient(mqttTlsClient);}
    else mqtt.setClient(tcpClient);
  }
  mqtt.setServer(mqttCfg.host,mqttCfg.port); mqtt.setCallback(mqttCallback); mqtt.setKeepAlive(15);
  lastMqttRetry=0;
}
void wsEventHandler(WStype_t type,uint8_t* payload,size_t length){
  switch(type){
    case WStype_CONNECTED:    wsBridge.setConnected(true);  break;
    case WStype_DISCONNECTED: wsBridge.setConnected(false); break;
    case WStype_BIN:          wsBridge.push(payload,length); break;
    default: break;
  }
}
void mqttCallback(char* topic,byte* payload,unsigned int length){
  if(strcmp(topic,MACHINE_STATE_TOPIC)==0){
    char msg[12]={0}; memcpy(msg,payload,min(length,(unsigned int)10));
    if(strcmp(msg,"RUNNING")==0) setMachineState(1);
    else if(strcmp(msg,"STOPPED")==0) setMachineState(2);
    return;
  }
  if(strcmp(topic,"esp32/sd/cmd")==0){
    StaticJsonDocument<128> cmd;
    if(!deserializeJson(cmd,payload,length)){
      const char* c=cmd["cmd"]|"";
      if(strcmp(c,"getInfo")==0) publishSDInfo();
      else if(strcmp(c,"snapshot")==0) sdLogRow();
    }
    return;
  }
  char msg[4]={0}; memcpy(msg,payload,min(length,(unsigned int)3));
  for(int i=0;i<8;i++)
    if(strlen(outputConfig[i].topic)>0&&strcmp(topic,outputConfig[i].topic)==0){ setOutput(i,strcmp(msg,"1")==0); break; }
}
void reconnectMQTT(){
  if(!eth_connected && WiFi.status()!=WL_CONNECTED) return;
  if(mqttCfg.host[0]=='\0') return;                              // no broker configured — skip silently
  if(strcmp(mqttCfg.mode,"cloud")==0&&!wsBridge.connected()) return;
  if(mqtt.connect(deviceName)){
    for(int i=0;i<8;i++) if(strlen(outputConfig[i].topic)>0) mqtt.subscribe(outputConfig[i].topic);
    mqtt.subscribe(MACHINE_STATE_TOPIC); mqtt.subscribe("esp32/sd/cmd");
  }
}

// ===========================================================
//  HTTP LOGIN / LOGOUT
// ===========================================================
void handleLogin(){
  if(server.method()==HTTP_GET){serveStatic("/login.html","text/html",true);}
  else if(server.method()==HTTP_POST){
    if(checkCredentials(server.arg("username"),server.arg("password"))){
      int slot=newSession();
      server.sendHeader(F("Set-Cookie"),String(F("session="))+sessions[slot].token+F("; Path=/; HttpOnly; SameSite=Strict"));
      server.sendHeader(F("Location"),F("/")); server.send(302);
    } else { server.sendHeader(F("Location"),F("/login?error=1")); server.send(302); }
  } else server.send(405,F("text/plain"),F("Method not allowed"));
}
void handleLogout(){ int slot=sessionIndex(false); if(slot>=0)sessions[slot].token[0]='\0'; server.sendHeader(F("Set-Cookie"),F("session=; Path=/; Max-Age=0")); server.sendHeader(F("Location"),F("/login")); server.send(302); }

// ===========================================================
//  API HANDLERS
// ===========================================================
void handleToggle(){
  if(!requireAuth()) return;
  int ch=server.arg("ch").toInt();
  if(ch<0||ch>7){server.send(400,F("text/plain"),F("Invalid channel"));return;}
  bool ns=!((outputState>>ch)&1);
  setOutput(ch,ns);
  server.send(200,F("text/plain"),ns?"1":"0");
}

void handleStatus(){
  if(!requireAuth()) return;
  char buf[280]; int pos=0;
  pos+=snprintf(buf+pos,sizeof(buf)-pos,"{\"inputs\":[");
  for(int i=0;i<8;i++){buf[pos++]=diCurrentlyOn[i]?'1':'0';if(i<7)buf[pos++]=',';}
  pos+=snprintf(buf+pos,sizeof(buf)-pos,"],\"outputs\":[");
  for(int i=0;i<8;i++){buf[pos++]=(outputState&(1<<i))?'1':'0';if(i<7)buf[pos++]=',';}
  String ip=eth_connected?ETH.localIP().toString():WiFi.localIP().toString();
  snprintf(buf+pos,sizeof(buf)-pos,"],\"ip\":\"%s\",\"network\":\"%s\",\"machineState\":\"%s\"}",
    ip.c_str(),eth_connected?"Ethernet":"WiFi",MACHINE_LABELS[machineStateIdx]);
  server.sendHeader(F("Cache-Control"),F("no-cache"));
  server.send(200,F("application/json"),buf);
}

void handleGetMetrics(){
  if(!requireAuth()) return;
  unsigned long now=millis(),rt=runtimeMs,dt=downtimeMs;
  if(machineStateIdx==1) rt+=now-lastMetricTickMs;
  else if(machineStateIdx==2) dt+=now-lastMetricTickMs;
  StaticJsonDocument<640> doc;
  JsonArray trig=doc.createNestedArray("triggers"), ont=doc.createNestedArray("onTimes");
  for(int i=0;i<8;i++){trig.add(triggerCount[i]);ont.add(getOnTime(i));}
  doc["cycleTime"]=lastCycleTimeMs; doc["rejects"]=rejectCount; doc["runtime"]=rt; doc["downtime"]=dt;
  String out; serializeJson(doc,out);
  server.sendHeader(F("Cache-Control"),F("no-cache"));
  server.send(200,F("application/json"),out);
}

void handleResetMetrics(){
  if(!requireAuth()) return;
  String target=server.arg("target"); unsigned long now=millis();
  if(target=="all"){
    for(int i=0;i<8;i++){triggerCount[i]=0;totalOnTimeMs[i]=0;if(diCurrentlyOn[i])lastOnStartMs[i]=now;}
    rejectCount=0;runtimeMs=0;downtimeMs=0;lastCycleTimeMs=0;lastMetricTickMs=now;
  } else if(target.startsWith("di")){
    int ch=target.substring(2).toInt();
    if(ch>=0&&ch<8){triggerCount[ch]=0;totalOnTimeMs[ch]=0;if(diCurrentlyOn[ch])lastOnStartMs[ch]=now;}
  } else if(target=="rejects") rejectCount=0;
  else if(target=="runtime"){ runtimeMs=0;downtimeMs=0;lastMetricTickMs=now; }
  else if(target=="cycle") lastCycleTimeMs=0;
  saveMetrics();
  server.send(200,F("text/plain"),F("OK"));
}

void handleGetConfig(){
  if(!requireAuth()) return;
  StaticJsonDocument<1024> doc;
  doc["deviceName"]=deviceName; doc["mqttMode"]=mqttCfg.mode;
  doc["mqttProto"]=mqttCfg.proto; doc["mqttHost"]=mqttCfg.host;
  doc["mqttPort"]=mqttCfg.port; doc["mqttPath"]=mqttCfg.path;
  doc["mqttConnected"]=mqtt.connected();
  for(int i=0;i<8;i++){
    doc["inputs"][i]=inputConfig[i].topic; doc["outputs"][i]=outputConfig[i].topic;
    doc["inputPubMs"][i]=inputConfig[i].pubIntervalMs;
    doc["outputPubMs"][i]=outputConfig[i].pubIntervalMs;
  }
  String out; serializeJson(doc,out);
  server.send(200,F("application/json"),out);
}

void handleGetRS485(){
  if(!requireAuth()) return;
  StaticJsonDocument<192> doc;
  doc["baud"]=rs485Config.baud; doc["parity"]=rs485Config.parity;
  doc["stopBits"]=rs485Config.stopBits; doc["dataBits"]=rs485Config.dataBits;
  doc["addr"]=rs485Config.addr;
  doc["pollIntervalMs"]=rs485Config.pollIntervalMs;
  doc["publishInterval"]=rs485Config.publishInterval;
  doc["deviceConnected"]=rs485DeviceConnected;
  doc["regCount"]=rs485RegCount;
  String out; serializeJson(doc,out);
  server.send(200,F("application/json"),out);
}

void handleGetWifiConfig() {
  if (!requireAuth()) return;
  StaticJsonDocument<768> doc;
  doc["ssid"] = wifiSsid;
  doc["credentialSource"] = wifiCredentialsFromNvs ? "Dashboard-saved (NVS)" : "USB setup defaults";
  doc["saved"] = wifiCredentialsFromNvs;
  doc["changing"] = wifiReconnectPending || wifiRollbackPending;
  doc["ethernet"] = ETH.connected() && ETH.localIP()!=IPAddress(0,0,0,0);
  doc["ethIp"] = "192.168.4.178";
  doc["ethMask"] = "255.255.254.0";
  doc["rssi"] = WiFi.status()==WL_CONNECTED ? WiFi.RSSI() : 0;
  doc["hasPassword"] = strlen(wifiPassword) > 0;
  doc["connected"] = WiFi.status() == WL_CONNECTED;
  doc["connectedSsid"] = WiFi.status() == WL_CONNECTED ? WiFi.SSID() : String("");
  doc["ip"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String("");
  String out;
  serializeJson(doc, out);
  server.sendHeader(F("Cache-Control"), F("no-store"));
  server.send(200, F("application/json"), out);
}

void handleSaveWifiConfig() {
  if (!requireAuth()) return;
  if (wifiReconnectPending || wifiRollbackPending) { server.send(409, F("text/plain"), F("A Wi-Fi change is already in progress. Wait for connection or rollback.")); return; }
  DynamicJsonDocument doc(512);
  if (deserializeJson(doc, server.arg("plain")) || !doc.is<JsonObject>()) {
    server.send(400, F("text/plain"), F("Invalid Wi-Fi configuration")); return;
  }

  if (doc["useFirmwareFallback"] | false) {
    strlcpy(previousWifiSsid, wifiSsid, sizeof(previousWifiSsid));
    strlcpy(previousWifiPassword, wifiPassword, sizeof(previousWifiPassword));
    previousWifiCredentialsFromNvs = wifiCredentialsFromNvs;
    if (!clearWifiCredentials()) {
      server.send(500, F("text/plain"), F("Could not clear saved Wi-Fi credentials")); return;
    }
    loadWifiCredentials();
    server.send(200, F("text/plain"), F("Saved Wi-Fi credentials cleared. Reconnecting with USB setup defaults; the dashboard may disconnect."));
    wifiReconnectAtMs = millis() + 800;
    wifiReconnectPending = true;
    wifiRollbackPending = true;
    return;
  }

  String requestedSsid = doc["ssid"] | "";
  String requestedPass = doc["password"] | "";
  bool openNetwork = doc["openNetwork"] | false;
  if (requestedSsid.length() == 0 || requestedSsid.length() > 32) {
    server.send(400, F("text/plain"), F("SSID must contain 1 to 32 characters")); return;
  }

  String finalPass;
  if (openNetwork) {
    finalPass = "";
  } else if (requestedPass.length() > 0) {
    finalPass = requestedPass;
  } else if (requestedSsid == String(wifiSsid)) {
    // Empty password means retain the current password for the same SSID.
    finalPass = wifiPassword;
  } else {
    server.send(400, F("text/plain"), F("Enter the password for the new SSID, or select the open-network option")); return;
  }

  if (finalPass.length() > 0 && (finalPass.length() < 8 || finalPass.length() > 63)) {
    server.send(400, F("text/plain"), F("Wi-Fi password must be 8 to 63 characters; choose open network for no password")); return;
  }

  strlcpy(previousWifiSsid, wifiSsid, sizeof(previousWifiSsid));
  strlcpy(previousWifiPassword, wifiPassword, sizeof(previousWifiPassword));
  previousWifiCredentialsFromNvs = wifiCredentialsFromNvs;
  if (!saveWifiCredentials(requestedSsid.c_str(), finalPass.c_str())) {
    server.send(500, F("text/plain"), F("Could not save Wi-Fi credentials to NVS")); return;
  }
  strlcpy(wifiSsid, requestedSsid.c_str(), sizeof(wifiSsid));
  strlcpy(wifiPassword, finalPass.c_str(), sizeof(wifiPassword));
  wifiCredentialsFromNvs = true;

  server.send(200, F("text/plain"), F("Wi-Fi credentials saved. Reconnecting now; the dashboard may disconnect. Rejoin the new Wi-Fi network and reopen the Waveshare IP address."));
  wifiReconnectAtMs = millis() + 800;
  wifiReconnectPending = true;
  wifiRollbackPending = true;
}


void handleGetHealth(){
  if(!requireAuth()) return;
  StaticJsonDocument<160> doc;
  doc["temp"]=temperatureRead(); doc["freeHeap"]=(uint32_t)ESP.getFreeHeap();
  doc["rssi"]=eth_connected?0:(int)WiFi.RSSI(); doc["cpuFreq"]=getCpuFrequencyMhz(); doc["uptime"]=millis();
  String out; serializeJson(doc,out);
  server.sendHeader(F("Cache-Control"),F("no-cache"));
  server.send(200,F("application/json"),out);
}

void handleSave(){
  if(!requireAuth()) return;
  String mode=server.arg("mqttMode"),proto=server.arg("mqttProto"),
         host=server.arg("mqttHost"),port=server.arg("mqttPort"),path=server.arg("mqttPath");
  bool mqttChanged=false;
  if(mode.length()>0){
    mqttChanged=(strcmp(mode.c_str(),mqttCfg.mode)!=0||strcmp(proto.c_str(),mqttCfg.proto)!=0||
                 (host.length()>0&&strcmp(host.c_str(),mqttCfg.host)!=0)||(port.length()>0&&port.toInt()!=mqttCfg.port));
    strlcpy(mqttCfg.mode,mode.c_str(),sizeof(mqttCfg.mode));
    strlcpy(mqttCfg.proto,proto.c_str(),sizeof(mqttCfg.proto));
    if(host.length()>0) strlcpy(mqttCfg.host,host.c_str(),sizeof(mqttCfg.host));
    if(port.length()>0) mqttCfg.port=port.toInt();
    if(path.length()>0) strlcpy(mqttCfg.path,path.c_str(),sizeof(mqttCfg.path));
    else if(strcmp(mqttCfg.mode,"local")==0) mqttCfg.path[0]='\0';
  }
  for(int i=0;i<8;i++){
    strlcpy(inputConfig[i].topic,  server.arg("in" +String(i)).c_str(),50);
    strlcpy(outputConfig[i].topic, server.arg("out"+String(i)).c_str(),50);
    String inPubMs  = server.arg("inPubMs"  +String(i));
    String outPubMs = server.arg("outPubMs" +String(i));
    if(inPubMs.length()>0)  inputConfig[i].pubIntervalMs  = (uint32_t)constrain(inPubMs.toInt(),0,60000);
    if(outPubMs.length()>0) outputConfig[i].pubIntervalMs = (uint32_t)constrain(outPubMs.toInt(),0,60000);
  }
  saveConfig();
  if(mqttChanged) applyMqttTransport();
  server.send(200,F("text/plain"),F("OK"));
}

void handleSaveRS(){
  if(!requireAuth()) return;
  rs485Config.baud           = server.arg("baud").toInt();
  rs485Config.stopBits       = server.arg("stopBits").toInt();
  rs485Config.dataBits       = server.arg("dataBits").toInt();
  rs485Config.publishInterval= constrain(server.arg("publishInterval").toInt(),100,60000);
  rs485Config.pollIntervalMs = constrain(server.arg("pollInterval").toInt(),50,60000);
  strlcpy(rs485Config.parity,server.arg("parity").c_str(),sizeof(rs485Config.parity));
  strlcpy(rs485Config.addr,  server.arg("addr").c_str(),  sizeof(rs485Config.addr));
  saveConfig();
  if(xSemaphoreTake(rs485Mutex,pdMS_TO_TICKS(500))==pdTRUE){ initRS485(); xSemaphoreGive(rs485Mutex); }
  else initRS485();
  server.send(200,F("text/plain"),F("OK"));
}

void handleGetRS485Regs(){
  if(!requireAuth()) return;
  String json="[";
  if(xSemaphoreTake(rs485Mutex,pdMS_TO_TICKS(200))==pdTRUE){
    for(int i=0;i<rs485RegCount;i++){
      RS485Register& r=rs485Regs[i];
      if(i>0) json+=",";
      char vs[32]; if(r.lastOk) snprintf(vs,sizeof(vs),"%.6g",r.lastVal); else strcpy(vs,"null");
      char te[80]={0}; int tp=0;
      for(int k=0;r.mqttTopic[k]&&tp<78;k++){if(r.mqttTopic[k]=='"')te[tp++]='\\'; te[tp++]=r.mqttTopic[k];}
      char tmp[320];
      snprintf(tmp,sizeof(tmp),"{\"name\":\"%s\",\"fc\":%d,\"addr\":%d,\"dt\":%d,\"scale\":%.6g"
        ",\"mqttTopic\":\"%s\",\"wr\":%s,\"en\":%s,\"ok\":%s,\"val\":%s}",
        r.name,r.fc,r.addr,r.dt,r.scale,te,r.wr?"true":"false",r.en?"true":"false",
        r.lastOk?"true":"false",vs);
      json+=tmp;
    }
    xSemaphoreGive(rs485Mutex);
  }
  json+="]";
  server.sendHeader(F("Cache-Control"),F("no-cache"));
  server.send(200,F("application/json"),json);
}

void handleSaveRS485Regs(){
  if(!requireAuth()) return;
  String body=server.arg("plain");
  if(!body.length()){server.send(400,F("text/plain"),F("Empty body"));return;}
  StaticJsonDocument<4096> doc;
  if(deserializeJson(doc,body)){server.send(400,F("text/plain"),F("JSON error"));return;}
  if(xSemaphoreTake(rs485Mutex,pdMS_TO_TICKS(500))==pdTRUE){
    rs485RegCount=0;
    for(JsonObject obj:doc.as<JsonArray>()){
      if(rs485RegCount>=MAX_RS485_REGS) break;
      RS485Register& r=rs485Regs[rs485RegCount];
      strlcpy(r.name,     obj["name"]     |"Reg",sizeof(r.name));
      strlcpy(r.mqttTopic,obj["mqttTopic"]|"",   sizeof(r.mqttTopic));
      r.fc=obj["fc"]|3; r.addr=obj["addr"]|0; r.dt=obj["dt"]|0;
      r.scale=obj["scale"]|1.0f; r.wr=obj["wr"]|false; r.en=obj["en"]|true;
      r.lastOk=false; r.lastVal=0.0f; r.lastPublishMs=0;
      rs485RegCount++;
    }
    xSemaphoreGive(rs485Mutex);
  }
  saveRS485Regs();
  server.send(200,F("text/plain"),F("OK"));
}

void handleWriteRS485Reg(){
  if(!requireAuth()) return;
  if(!rs485Initialized){server.send(503,F("text/plain"),F("RS485 not ready"));return;}
  int idx=server.arg("idx").toInt(); float val=server.arg("val").toFloat();
  if(idx<0||idx>=rs485RegCount){server.send(400,F("text/plain"),F("Invalid index"));return;}
  RS485Register& r=rs485Regs[idx];
  if(!r.wr){server.send(400,F("text/plain"),F("Read-only register"));return;}
  if(r.fc!=1&&r.fc!=3){server.send(400,F("text/plain"),F("Write only for FC01/FC03"));return;}
  uint8_t result=ModbusMaster::ku8MBInvalidCRC;
  if(xSemaphoreTake(rs485Mutex,pdMS_TO_TICKS(500))==pdTRUE){
    if(r.fc==1){ result=modbusNode.writeSingleCoil(r.addr,(uint16_t)(val!=0?0xFF00:0x0000)); }
    else {
      switch(r.dt){
        case 0: result=modbusNode.writeSingleRegister(r.addr,(uint16_t)val); break;
        case 1: result=modbusNode.writeSingleRegister(r.addr,(uint16_t)(int16_t)val); break;
        case 3: result=modbusNode.writeSingleRegister(r.addr,(uint16_t)(val/(r.scale!=0?r.scale:1.0f))); break;
        case 2:{float fv=val;uint32_t raw;memcpy(&raw,&fv,sizeof(float));
          modbusNode.setTransmitBuffer(0,(uint16_t)(raw>>16));modbusNode.setTransmitBuffer(1,(uint16_t)(raw&0xFFFF));
          result=modbusNode.writeMultipleRegisters(r.addr,2);break;}
        default: result=modbusNode.writeSingleRegister(r.addr,(uint16_t)val); break;
      }
    }
    xSemaphoreGive(rs485Mutex);
  } else {server.send(503,F("text/plain"),F("RS485 busy"));return;}
  if(result==ModbusMaster::ku8MBSuccess) server.send(200,F("text/plain"),F("OK"));
  else {char m[32];snprintf(m,sizeof(m),"Modbus error 0x%02X",result);server.send(500,F("text/plain"),m);}
}

// ── DO Rules API ──────────────────────────────────────────────────
void handleGetDoRules(){
  if(!requireAuth()) return;
  StaticJsonDocument<4096> doc;
  JsonArray arr=doc.to<JsonArray>();
  for(int i=0;i<doRuleCount;i++){
    DoRule& rule=doRules[i]; JsonObject obj=arr.createNestedObject();
    obj["doIdx"]=rule.doIdx; obj["enabled"]=rule.enabled;
    JsonArray ca=obj.createNestedArray("conds");
    for(int c=0;c<rule.condCount;c++){
      JsonObject co=ca.createNestedObject();
      co["diIdx"]=rule.conds[c].diIdx; co["state"]=rule.conds[c].state; co["op"]=rule.conds[c].op;
    }
  }
  String out; serializeJson(doc,out);
  server.sendHeader(F("Cache-Control"),F("no-cache"));
  server.send(200,F("application/json"),out);
}

void handleSaveDoRules(){
  if(!requireAuth()) return;
  String body=server.arg("plain");
  if(!body.length()){server.send(400,F("text/plain"),F("Empty body"));return;}
  StaticJsonDocument<4096> doc;
  if(deserializeJson(doc,body)){server.send(400,F("text/plain"),F("JSON error"));return;}
  doRuleCount=0;
  for(JsonObject obj:doc.as<JsonArray>()){
    if(doRuleCount>=MAX_DO_RULES) break;
    DoRule& rule=doRules[doRuleCount];
    rule.doIdx=obj["doIdx"]|0; rule.enabled=obj["enabled"]|false; rule.condCount=0;
    for(JsonObject c:obj["conds"].as<JsonArray>()){
      if(rule.condCount>=MAX_RULE_COND) break;
      rule.conds[rule.condCount].diIdx=c["diIdx"]|0;
      rule.conds[rule.condCount].state=c["state"]|1;
      rule.conds[rule.condCount].op   =c["op"]   |0;
      rule.condCount++;
    }
    doRuleCount++;
  }
  saveDoRules();
  server.send(200,F("text/plain"),F("OK"));
}

void handleSetCustomEff(){
  if(!requireAuth()) return;
  String v=server.arg("eff"); customEffPct=v.length()>0?v.toFloat():-1.0f;
  server.send(200,F("text/plain"),F("OK"));
}

// ── Telegram API ──────────────────────────────────────────────────
void handleGetTelegramConfig(){
  if(!requireAuth()) return;
  StaticJsonDocument<256> doc;
  bool ht=strlen(tgConfig.botToken)>8;
  doc["tokenMasked"]=ht?String(tgConfig.botToken).substring(0,8)+"........":"";
  doc["hasToken"]=ht; doc["chatId"]=tgConfig.chatId;
  doc["enabled"]=tgConfig.enabled; doc["rejectThreshold"]=tgConfig.rejectThreshold;
  doc["botReady"]=tgInitialized;
  String out; serializeJson(doc,out);
  server.send(200,F("application/json"),out);
}
void handleSaveTelegramConfig(){
  if(!requireAuth()) return;
  String token=server.arg("botToken"),chatId=server.arg("chatId"),en=server.arg("enabled"),thresh=server.arg("rejectThreshold");
  if(token.length()>8&&!token.endsWith("........")) strlcpy(tgConfig.botToken,token.c_str(),sizeof(tgConfig.botToken));
  if(chatId.length()>0) strlcpy(tgConfig.chatId,chatId.c_str(),sizeof(tgConfig.chatId));
  tgConfig.enabled=(en=="1"||en=="true");
  if(thresh.length()>0) tgConfig.rejectThreshold=constrain(thresh.toInt(),0,9999);
  saveTelegramConfig(); initTelegramBot();
  server.send(200,F("text/plain"),F("OK"));
}
void handleTelegramTest(){
  if(!requireAuth()) return;
  if(!tgInitialized||!tgConfig.enabled||!strlen(tgConfig.chatId)){server.send(400,F("text/plain"),F("Bot not configured or disabled"));return;}
  sdLogRow(); saveConfig(); saveTelegramConfig(); saveMetrics();
  tgSend(F("*Test OK!* All configs saved. Bot is live."));
  server.send(200,F("text/plain"),F("Queued — check Telegram in ~3 seconds"));
}

// ── SD Card API ───────────────────────────────────────────────────
void handleSDInfo(){
  if(!requireAuth()) return;
  StaticJsonDocument<256> doc;
  doc["mounted"]=sdMounted; doc["logEnabled"]=sdLogEnabled;
  doc["logIntervalSec"]=sdLogIntervalSec; doc["logRotateIntervalSec"]=logRotateIntervalSec;
  String clf=String(currentLogFile); if(clf.startsWith("/")) clf=clf.substring(1);
  doc["currentLogFile"]=clf;
  if(sdMounted){
    uint8_t t=SD_MMC.cardType();
    doc["cardType"]=(t==CARD_MMC)?"MMC":(t==CARD_SD)?"SDSC":(t==CARD_SDHC)?"SDHC":"?";
    doc["totalMB"]=(uint32_t)(SD_MMC.cardSize()/(1024*1024));
    doc["usedMB"] =(uint32_t)(SD_MMC.usedBytes()/(1024*1024));
    doc["freeMB"] =(uint32_t)((SD_MMC.cardSize()-SD_MMC.usedBytes())/(1024*1024));
  }
  String out; serializeJson(doc,out);
  server.sendHeader(F("Cache-Control"),F("no-cache"));
  server.send(200,F("application/json"),out);
}
void handleSDFiles(){
  if(!requireAuth()) return;
  if(!sdMounted){server.send(503,F("application/json"),F("{\"error\":\"SD not mounted\"}"));return;}
  String json="["; File root=SD_MMC.open("/"); bool first=true;
  if(root){ File entry=root.openNextFile();
    while(entry){
      if(!entry.isDirectory()){
        if(!first) json+=','; String nm=String(entry.name()); if(nm.startsWith("/")) nm=nm.substring(1);
        char ts[20]="--"; time_t lw=entry.getLastWrite();
        if(lw>1577836800L){struct tm* t=localtime(&lw);strftime(ts,sizeof(ts),"%Y-%m-%d %H:%M",t);}
        json+="{\"name\":\""+nm+"\",\"size\":"+String(entry.size())+",\"lastWrite\":\""+String(ts)+"\"}";
        first=false;
      }
      entry=root.openNextFile();
    }
    root.close();
  }
  json+=']';
  server.sendHeader(F("Cache-Control"),F("no-cache"));
  server.send(200,F("application/json"),json);
}
void handleSDRead(){
  if(!requireAuth()) return;
  if(!sdMounted){server.send(503,F("text/plain"),F("SD not mounted"));return;}
  String fname="/"+server.arg("file");
  File f=SD_MMC.open(fname.c_str(),FILE_READ); if(!f){server.send(404,F("text/plain"),F("Not found"));return;}
  size_t toRead=min((size_t)f.size(),(size_t)16384); String content=""; content.reserve(toRead+1);
  for(size_t i=0;i<toRead;i++) content+=(char)f.read(); f.close();
  server.sendHeader(F("Cache-Control"),F("no-cache"));
  server.send(200,F("text/plain"),content);
}
void handleSDDownload(){
  if(!requireAuth()) return;
  if(!sdMounted){server.send(503,F("text/plain"),F("SD not mounted"));return;}
  String fname="/"+server.arg("file");
  File f=SD_MMC.open(fname.c_str(),FILE_READ); if(!f){server.send(404,F("text/plain"),F("Not found"));return;}
  server.sendHeader(F("Content-Disposition"),"attachment; filename=\""+server.arg("file")+"\"");
  server.sendHeader(F("Cache-Control"),F("no-cache"));
  server.streamFile(f,F("text/csv")); f.close();
}
void handleSDDelete(){
  if(!requireAuth()) return;
  if(!sdMounted){server.send(503,F("text/plain"),F("SD not mounted"));return;}
  String fname="/"+server.arg("file");
  server.send(SD_MMC.remove(fname.c_str())?200:500,F("text/plain"),SD_MMC.remove(fname.c_str())?F("Deleted"):F("Failed"));
}
void handleSDClearAllLogs(){
  if(!requireAuth()) return;
  if(!sdMounted){server.send(503,F("text/plain"),F("SD not mounted"));return;}
  int deleted=0; File root=SD_MMC.open("/");
  if(root){ File entry=root.openNextFile();
    while(entry){
      if(!entry.isDirectory()){ String nm="/"+String(entry.name());
        if(strcmp(nm.c_str(),currentLogFile)!=0){ entry.close(); SD_MMC.remove(nm.c_str()); deleted++; entry=root.openNextFile(); continue; }
      }
      entry=root.openNextFile();
    }
    root.close();
  }
  char msg[40]; snprintf(msg,sizeof(msg),"Deleted %d file(s)",deleted);
  server.send(200,F("text/plain"),msg);
}
void handleSDSnapshot(){ if(!requireAuth()) return; sdLogRow(); server.send(200,F("text/plain"),F("Snapshot written")); }
void handleSDLogConfig(){
  if(!requireAuth()) return;
  if(server.method()==HTTP_POST){
    String iv=server.arg("interval"),en=server.arg("enabled"),ri=server.arg("rotateInterval");
    if(iv.length()>0){int v=iv.toInt();if(v>=5&&v<=3600)sdLogIntervalSec=v;}
    if(en.length()>0) sdLogEnabled=(en=="1"||en=="true");
    if(ri.length()>0){long v=ri.toInt();if(v>=60&&v<=86400)logRotateIntervalSec=(unsigned long)v;}
    saveConfig(); server.send(200,F("text/plain"),F("OK"));
  } else {
    StaticJsonDocument<96> doc; doc["interval"]=sdLogIntervalSec; doc["enabled"]=sdLogEnabled; doc["rotateInterval"]=logRotateIntervalSec;
    String out; serializeJson(doc,out); server.send(200,F("application/json"),out);
  }
}

// ===========================================================
//  NETWORK EVENT
// ===========================================================
void preferWifiRoute(){
  if(WiFi.status()==WL_CONNECTED && strlen(ethCfg.gw)==0 && !ethCfg.dhcp) WiFi.STA.setDefault();
}

void WiFiEvent(WiFiEvent_t event){
  switch(event){
    case ARDUINO_EVENT_ETH_START:        ETH.setHostname("esp32-gui"); break;
    case ARDUINO_EVENT_ETH_CONNECTED:    eth_link=true;  Serial.println(F("ETH link up")); break;
    case ARDUINO_EVENT_ETH_DISCONNECTED: trainingDhcp.noteLinkDown(); eth_link=false; eth_connected=false; Serial.println(F("ETH link down")); break;
    case ARDUINO_EVENT_ETH_GOT_IP:       eth_connected=true; Serial.print(F("ETH IP: ")); Serial.println(ETH.localIP()); preferWifiRoute(); break;
    case ARDUINO_EVENT_ETH_LOST_IP:      trainingDhcp.noteLinkDown(); eth_connected=false; break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:  Serial.print(F("WiFi IP: ")); Serial.println(WiFi.localIP()); preferWifiRoute(); break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED: Serial.println(F("WiFi disconnected")); break;
    default: break;
  }
}

void startEthernet(){
  SPI.begin(ETH_PIN_SCLK, ETH_PIN_MISO, ETH_PIN_MOSI);
  if(!ETH.begin(ETH_PHY_W5500, 1, ETH_PIN_CS, ETH_PIN_INT, ETH_PIN_RST, SPI)){ Serial.println(F("ETH (W5500) init failed")); return; }
  if(!ethCfg.dhcp){
    IPAddress ip, mask, gw(0,0,0,0);
    if(!ip.fromString(ethCfg.ip)) ip=IPAddress(192,168,4,178);
    if(!mask.fromString(ethCfg.mask)) mask=IPAddress(255,255,254,0);
    if(strlen(ethCfg.gw)) gw.fromString(ethCfg.gw);
    if(!ETH.config(ip, gw, mask)) Serial.println(F("Static Ethernet configuration failed"));
  }
}

// ===========================================================
//  SETUP
// ===========================================================
void setup(){
  Serial.begin(115200);
  Serial.println(F("Booting..."));

  for(int i=0;i<8;i++){ pinMode(inputPins[i],INPUT_PULLUP); lastRawState[i]=HIGH; debounceTimer[i]=0; }

  Wire.begin(42,41);
  initOutputs();                       // set expander pins as outputs, all DO OFF

  pinMode(RS485_DE,OUTPUT); digitalWrite(RS485_DE,LOW);

  guiFilesReady=LittleFS.begin(true) && installDashboardAssets();
  Serial.println(guiFilesReady?F("Dashboard files ready"):F("Dashboard filesystem failed"));
  guiLoadSettings();
  if(!guiConfigured || !guiFilesReady) { Serial.println(F("Waiting for USB dashboard setup")); return; }

  loadConfig(); loadWifiCredentials(); loadUsers(); loadTelegramConfig(); loadMetrics(); loadRS485Regs(); loadDoRules();

  // SD Card
  pinMode(NET_SCS,OUTPUT); digitalWrite(NET_SCS,HIGH);
  if(!SD_MMC.setPins(SD_CLK,SD_CMD,SD_D0)) Serial.println(F("SD pin map failed"));
  else if(!SD_MMC.begin("/sdcard",true,false,10000)) Serial.println(F("SD mount failed"));
  else { sdMounted=true; Serial.println(F("SD mounted OK")); }

  // Network
  WiFi.onEvent(WiFiEvent);
  startEthernet();                                  // static by default; no DHCP server until USB opt-in
  WiFi.persistent(false); WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  if(wifiSsid[0]) WiFi.begin(wifiSsid,wifiPassword);  // optional Wi-Fi
  unsigned long cs=millis();
  while(wifiSsid[0] && WiFi.status()!=WL_CONNECTED){ if(millis()-cs>15000) break; Serial.print(F(".")); delay(200); }
  Serial.println();
  if(WiFi.status()==WL_CONNECTED) { Serial.print(F("WiFi IP: ")); Serial.println(WiFi.localIP()); preferWifiRoute(); }
  else Serial.println(F("WiFi not connected"));
  if(eth_connected) { Serial.print(F("ETH IP: ")); Serial.println(ETH.localIP()); }
  else Serial.println(eth_link ? F("ETH link up, no IP yet") : F("ETH: no cable"));

  lastMetricTickMs=millis(); lastMetricAccMs=millis(); lastMetricsSaveMs=millis();

  configTime(8*3600,0,"pool.ntp.org","time.cloudflare.com");
  struct tm ntpCheck; for(int i=0;WiFi.status()==WL_CONNECTED && i<5;i++) if(getLocalTime(&ntpCheck,1000)) break;

  if(sdMounted) initLogFile();
  initRS485();
  applyMqttTransport();

  // FreeRTOS primitives
  ioMutex    = xSemaphoreCreateMutex();
  rs485Mutex = xSemaphoreCreateMutex();
  tgOutQueue = xQueueCreate(6,256);
  initTelegramBot();
  xTaskCreatePinnedToCore(telegramTask,"TGTask",  12288,NULL,1,&tgTaskHandle,   0);
  xTaskCreatePinnedToCore(rs485Task,  "RS485Task", 4096,NULL,1,&rs485TaskHandle,0);

  // HTTP routes
  const char* headerKeys[]={"Cookie"};
  server.collectHeaders(headerKeys,1);

  server.on("/login",  handleLogin);
  server.on("/logout", handleLogout);

  // Static assets
  server.on("/style.css",      HTTP_GET,[](){serveStatic("/style.css",     "text/css");});
  server.on("/shrdc_logo.png", HTTP_GET,[](){serveStatic("/shrdc_logo.png","image/png");});
  server.on("/msf_logo.png",   HTTP_GET,[](){serveStatic("/msf_logo.png",  "image/png");});
  server.on("/variables.json", HTTP_GET,[](){if(!requireAuth()) return; serveStatic("/variables.json","application/json");});

  // Pages
  server.on("/",         HTTP_GET,[](){if(!requireAuth()) return; serveStatic("/index.html",  "text/html",true);});
  server.on("/iot",      HTTP_GET,[](){if(!requireAuth()) return; serveStatic("/iot.html",    "text/html",true);});
  server.on("/sdcard",   HTTP_GET,[](){if(!requireAuth()) return; serveStatic("/sdcard.html", "text/html",true);});
  server.on("/telegram", HTTP_GET,[](){if(!requireAuth()) return; serveStatic("/telegram.html","text/html",true);});

  server.on("/network", HTTP_GET,[](){if(!requireAuth()) return; serveStatic("/network.html","text/html",true);});

  // Legacy redirects
  server.on("/mqtt",       HTTP_GET,[](){server.sendHeader("Location","/iot"); server.send(301);});
  server.on("/rs485",      HTTP_GET,[](){server.sendHeader("Location","/iot"); server.send(301);});
  server.on("/monitoring", HTTP_GET,[](){server.sendHeader("Location","/");   server.send(301);});

  // API
  server.on("/toggle",        handleToggle);
  server.on("/status",        handleStatus);
  server.on("/getConfig",     handleGetConfig);
  server.on("/getRS485",      handleGetRS485);
  server.on("/getMetrics",    handleGetMetrics);
  server.on("/getHealth",     handleGetHealth);
  server.on("/getWifiConfig", HTTP_GET, handleGetWifiConfig);
  server.on("/saveWifiConfig", HTTP_POST, handleSaveWifiConfig);
  server.on("/save",          HTTP_POST,handleSave);
  server.on("/saveRS",        HTTP_POST,handleSaveRS);
  server.on("/resetMetrics",  HTTP_POST,handleResetMetrics);
  server.on("/getRS485Regs",  HTTP_GET, handleGetRS485Regs);
  server.on("/saveRS485Regs", HTTP_POST,handleSaveRS485Regs);
  server.on("/writeRS485Reg", HTTP_POST,handleWriteRS485Reg);
  server.on("/getDoRules",    HTTP_GET, handleGetDoRules);
  server.on("/saveDoRules",   HTTP_POST,handleSaveDoRules);
  server.on("/setCustomEff",  HTTP_POST,handleSetCustomEff);
  server.on("/sdInfo",         HTTP_GET, handleSDInfo);
  server.on("/sdFiles",        HTTP_GET, handleSDFiles);
  server.on("/sdRead",         HTTP_GET, handleSDRead);
  server.on("/sdDownload",     HTTP_GET, handleSDDownload);
  server.on("/sdDelete",       HTTP_POST,handleSDDelete);
  server.on("/sdSnapshot",     HTTP_POST,handleSDSnapshot);
  server.on("/sdLogConfig",    handleSDLogConfig);
  server.on("/sdClearAllLogs", HTTP_POST,handleSDClearAllLogs);
  server.on("/getTelegramConfig",  HTTP_GET, handleGetTelegramConfig);
  server.on("/saveTelegramConfig", HTTP_POST,handleSaveTelegramConfig);
  server.on("/telegramTest",       HTTP_POST,handleTelegramTest);

  server.begin(); guiHttpReady=true;
  Serial.println(F("HTTP server started"));
  String ip=eth_connected?ETH.localIP().toString():WiFi.localIP().toString();
  tgSend("*ESP32 Online*\nIP: `"+ip+"`");
}

// ===========================================================
//  LOOP
// ===========================================================
void loop(){
  trainingDhcp.poll();
  guiPollSerial();
  if(!guiConfigured || !guiFilesReady || !guiHttpReady){delay(10);return;}
  server.handleClient();
  // Defer Wi-Fi changes until after the HTTP response has been sent.
  if(wifiReconnectPending && (int32_t)(millis()-wifiReconnectAtMs)>=0){
    wifiReconnectPending=false;
    Serial.println(F("Applying Wi-Fi credentials"));
    WiFi.disconnect(false,false);
    delay(100);
    if(wifiSsid[0]) {WiFi.begin(wifiSsid,wifiPassword); if(wifiRollbackPending) wifiRollbackAtMs=millis()+60000UL;}
    else {wifiRollbackPending=false; wifiRollbackAtMs=0;}
  }
  if(wifiRollbackPending && wifiRollbackAtMs){
    if(WiFi.status()==WL_CONNECTED && WiFi.SSID()==String(wifiSsid)){
      wifiRollbackPending=false;
      wifiRollbackAtMs=0;
      Serial.println(F("New Wi-Fi credentials connected successfully"));
    } else if((int32_t)(millis()-wifiRollbackAtMs)>=0){
      Serial.println(F("New Wi-Fi connection failed for 60 s; restoring previous credentials"));
      if(previousWifiCredentialsFromNvs){
        if(!saveWifiCredentials(previousWifiSsid,previousWifiPassword)) Serial.println(F("WARNING: could not persist restored Wi-Fi credentials"));
      } else {
        if(!clearWifiCredentials()) Serial.println(F("WARNING: could not clear failed Wi-Fi credentials"));
      }
      strlcpy(wifiSsid,previousWifiSsid,sizeof(wifiSsid));
      strlcpy(wifiPassword,previousWifiPassword,sizeof(wifiPassword));
      wifiCredentialsFromNvs=previousWifiCredentialsFromNvs;
      wifiRollbackPending=false;
      wifiRollbackAtMs=0;
      wifiReconnectAtMs=millis()+500;
      wifiReconnectPending=true;
    }
  }
  if(strcmp(mqttCfg.mode,"cloud")==0) wsClient.loop();
  mqtt.loop();

  if(!mqtt.connected()){
    unsigned long now=millis();
    if(now-lastMqttRetry>mqttRetryInterval){ lastMqttRetry=now; reconnectMQTT(); }
  }

  unsigned long now=millis();

  // Telegram reset flag
  if(tgResetMetricsFlag){
    tgResetMetricsFlag=false;
    for(int i=0;i<8;i++){triggerCount[i]=0;totalOnTimeMs[i]=0;if(diCurrentlyOn[i])lastOnStartMs[i]=now;}
    rejectCount=0;runtimeMs=0;downtimeMs=0;lastCycleTimeMs=0;lastMetricTickMs=now;
    saveMetrics();
  }

  // Runtime/Downtime accumulation (100 ms tick)
  if(now-lastMetricAccMs>=100){
    unsigned long elapsed=now-lastMetricTickMs;
    if(machineStateIdx==1) runtimeMs+=elapsed;
    else if(machineStateIdx==2) downtimeMs+=elapsed;
    lastMetricTickMs=now; lastMetricAccMs=now;
  }

  // Periodic metrics save every 5 min
  if(now-lastMetricsSaveMs>=300000UL){ lastMetricsSaveMs=now; saveMetrics(); }

  // SD log rotation
  if(sdMounted&&currentLogFile[0]!='\0')
    if(now-logFileStartMs>=logRotateIntervalSec*1000UL) initLogFile();

  // SD periodic logging (live data only — no read-back from SD)
  if(sdMounted&&sdLogEnabled)
    if(now-lastSdLogMs>=(unsigned long)sdLogIntervalSec*1000UL){ lastSdLogMs=now; sdLogRow(); }

  // Per-topic periodic MQTT heartbeat for DI
  if(mqtt.connected()){
    for(int i=0;i<8;i++){
      if(inputConfig[i].pubIntervalMs>0 && strlen(inputConfig[i].topic)>0){
        if(now-diLastPubMs[i]>=inputConfig[i].pubIntervalMs){
          diLastPubMs[i]=now;
          mqtt.publish(inputConfig[i].topic, diCurrentlyOn[i]?"1":"0");
        }
      }
      if(outputConfig[i].pubIntervalMs>0 && strlen(outputConfig[i].topic)>0){
        if(now-doLastPubMs[i]>=outputConfig[i].pubIntervalMs){
          doLastPubMs[i]=now;
          mqtt.publish(outputConfig[i].topic, ((outputState>>i)&1)?"1":"0");
        }
      }
    }
  }

  // DI scan every 5 ms
  if(now-lastDiScanMs<5) return;
  lastDiScanMs=now;
  bool anyDiChanged=false;

  for(int i=0;i<8;i++){
    int raw=digitalRead(inputPins[i]);
    if(raw!=lastRawState[i]){ lastRawState[i]=raw; debounceTimer[i]=now; }
    if((now-debounceTimer[i])>=DEBOUNCE_MS){
      // Active-LOW opto: LOW = input ON, HIGH = input OFF
      int logical=(raw==LOW)?1:0;
      if(logical!=(int)diCurrentlyOn[i]){
        diCurrentlyOn[i]=(logical==1);
        anyDiChanged=true;
        if(logical==1){
          triggerCount[i]++; lastOnStartMs[i]=now;
          if(i==3){ cycleStartMs=now; cycleActive=true; }
          if(i==5&&cycleActive){ lastCycleTimeMs=now-cycleStartMs; cycleActive=false; }
          if(i==6){
            rejectCount++;
            if(tgConfig.rejectThreshold>0&&(rejectCount%(unsigned long)tgConfig.rejectThreshold==0))
              tgSend("*Reject Alert!* Total: *"+String(rejectCount)+"*");
          }
        } else { totalOnTimeMs[i]+=now-lastOnStartMs[i]; }
        autoUpdateMachineState(i,logical);
        // On-change MQTT publish for DI
        if(strlen(inputConfig[i].topic)>0&&mqtt.connected())
          mqtt.publish(inputConfig[i].topic,logical?"1":"0");
      }
    }
  }

  // Re-evaluate all DO logic rules whenever any DI changed
  if(anyDiChanged) evaluateDoRules();
}
