#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <WebServer.h>

// Pin map follows the Waveshare board documentation and existing STA drivers.
static const uint8_t inputs[] = {4,5,6,7,8,9,10,11};
static const uint8_t expander = 0x20;
Preferences prefs;
WiFiClient net;
PubSubClient mqtt(net);
WebServer web(80);
bool webStarted = false;
String ssid, pass, host, device, user, secret, line;
uint16_t port = 1883;
uint8_t outputs = 0;
bool ioReady = false, overflow = false, wasConnected = false;
uint32_t lastConnect = 0, lastReport = 0;
static const char *controlTopic = "waveshare/control";
static const char *statusTopic = "waveshare/status";
// Reference slide 10: physical LOW activates DO1. Logical 1 means ON.
// Confirm polarity on actual hardware with field loads disconnected.
static const uint8_t offLatch = 0xFF;
bool regWrite(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(expander); Wire.write(reg); Wire.write(value);
  return Wire.endTransmission() == 0;
}
bool setOutputs(uint8_t mask) {
  if (!ioReady) return false;
  if (!regWrite(1,(uint8_t)~mask)) { ioReady=false; regWrite(1,offLatch); return false; }
  outputs = mask; return true;
}
String statusJson() {
  StaticJsonDocument<768> doc;
  doc["online"] = mqtt.connected();
  doc["ioReady"] = ioReady;
  JsonObject data = doc.createNestedObject("data");
  for (int i=0;i<8;i++) {
    String ch = "CH"+String(i+1), di = "DI"+String(i+1);
    if (ioReady) data[ch] = (outputs >> i) & 1;
    else data[ch] = nullptr;
    data[di] = digitalRead(inputs[i]) == LOW ? 1 : 0;
  }
  String body; serializeJson(doc,body); return body;
}
void report() {
  if (mqtt.connected()) mqtt.publish(statusTopic,statusJson().c_str(),false);
}
void receive(char *name, byte *payload, unsigned int length) {
  if (strcmp(name,controlTopic) != 0 || length == 0 || length > 384 || !ioReady) return;
  StaticJsonDocument<512> doc;
  if (deserializeJson(doc,payload,length)) return;
  JsonObject data = doc["data"].as<JsonObject>();
  if (data.isNull() || data.size() == 0 || data.size() > 8) return;
  uint8_t mask = outputs;
  // Validate every key and value before writing any output.
  for (JsonPair kv : data) {
    String key = kv.key().c_str();
    if (key.length()!=3 || !key.startsWith("CH") || key[2]<'1' || key[2]>'8' || !kv.value().is<int>()) return;
    int v = kv.value().as<int>(); if (v!=0 && v!=1) return;
    uint8_t bit=1 << (key[2]-'1');
    if (v) mask |= bit; else mask &= ~bit;
  }
  setOutputs(mask);
  report();
}
const char dashboard[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Waveshare MQTT status</title><style>body{margin:0;background:#f1f3f5;font:16px system-ui;color:#263238}header{background:#333;color:white;padding:20px;text-align:center}main{max-width:760px;margin:24px auto;padding:16px}section{background:white;border-radius:10px;padding:16px;margin:12px 0}h2{font-size:19px}#channels{display:grid;grid-template-columns:1fr 1fr;gap:10px}.item{display:flex;justify-content:space-between;padding:10px;background:#f4f5f6;border-radius:6px}.on{color:#137b39;font-weight:bold}.off{color:#53606b}small{color:#53606b}</style></head><body><header><strong>ESP32-S3-POE-ETH-8DI-8DO</strong></header><main><section><h2>MQTT status dashboard</h2><p id="connection">Waiting for board status...</p><small>Read-only learning monitor. Use Node-RED Inject nodes to change outputs.</small></section><section><h2>Digital outputs / inputs</h2><div id="channels"></div><p><small>ON/OFF is firmware-reported logical state, not physical load feedback. Verify actual polarity before attaching loads.</small></p></section></main><script>const channels=document.querySelector('#channels');const cells={};for(let i=1;i<=8;i++){for(const prefix of ['CH','DI']){const key=prefix+i;const row=document.createElement('div');row.className='item';const name=document.createElement('span');name.textContent=key;const val=document.createElement('span');val.textContent='Unknown';row.append(name,val);channels.append(row);cells[key]=val;}}async function update(){try{const r=await fetch('/status',{cache:'no-store'});if(!r.ok)throw Error();const s=await r.json();document.querySelector('#connection').textContent='MQTT: '+(s.online?'Connected':'Disconnected')+' | Output expander: '+(s.ioReady?'Ready':'Error');for(const [key,el] of Object.entries(cells)){const v=s.data[key];el.textContent=v===1?'ON':v===0?'OFF':'Unknown';el.className=v===1?'on':'off';}}catch(e){document.querySelector('#connection').textContent='Board unreachable';for(const el of Object.values(cells)){el.textContent='Unknown';el.className='off';}}finally{setTimeout(update,1000);}}update();</script></body></html>)HTML";
void startWeb() {
  web.on("/", HTTP_GET, [](){ web.send_P(200,"text/html",dashboard); });
  web.on("/status", HTTP_GET, [](){ web.sendHeader("Cache-Control","no-store"); web.send(200,"application/json",statusJson()); });
  web.begin(); webStarted=true;
}
int nibble(char c) { if(c>='0'&&c<='9') return c-'0'; if(c>='a'&&c<='f') return c-'a'+10; if(c>='A'&&c<='F') return c-'A'+10; return -1; }
bool decode(const String &s,String &out) {
  out=""; if(s.length()%2) return false;
  for(size_t i=0;i<s.length();i+=2){ int a=nibble(s[i]),b=nibble(s[i+1]); if(a<0||b<0||(!a&&!b))return false; out+=(char)(a*16+b); } return true;
}
bool validId(const String &s){ if(!s.length()||s.length()>48)return false; for(size_t i=0;i<s.length();i++){ char c=s[i]; if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_')) return false; } return true; }
void command(const String &s) {
  if(s=="MQTT_STATUS") {
    Serial.printf("{\"type\":\"mqtt_status\",\"version\":\"2.0.0\",\"wifi\":%s,\"mqtt\":%s,\"io\":%s,\"ip\":\"%s\",\"device\":\"%s\",\"port\":%u,\"code\":%d}\n",WiFi.status()==WL_CONNECTED?"true":"false",mqtt.connected()?"true":"false",ioReady?"true":"false",WiFi.localIP().toString().c_str(),device.c_str(),(unsigned)port,mqtt.state()); return;
  }
  if(!s.startsWith("MQTT_CONFIG_V2|")) return;
  String values[7]; int start=15; bool ok=true;
  for(int i=0;i<7;i++){ int end=s.indexOf('|',start); if(i==6){ if(end>=0)ok=false; end=s.length(); } if(end<0){ok=false;break;} if(!decode(s.substring(start,end),values[i]))ok=false; start=end+1; }
  IPAddress addr; long p=values[3].toInt();
  ok=ok&&values[0].length()>0&&values[0].length()<=32&&(values[1].isEmpty()||(values[1].length()>=8&&values[1].length()<=63))&&addr.fromString(values[2])&&addr[0]!=127&&addr[0]!=0&&p>=1&&p<=65535&&validId(values[4])&&values[5].length()<=64&&values[6].length()<=128&&(values[5].isEmpty()==values[6].isEmpty());
  if(!ok){Serial.println("{\"type\":\"mqtt_config_error\"}");return;}
  setOutputs(0);
  if(mqtt.connected()){mqtt.publish(statusTopic,"{\"online\":false}",false);mqtt.disconnect();}
  if(!prefs.begin("ws-mqtt-v2",false)){Serial.println("{\"type\":\"mqtt_config_error\"}");return;}
  const char *keys[]={"ssid","pass","host","port","device","user","secret"};
  bool saved=true;
  for(int i=0;i<7;i++) { prefs.putString(keys[i],values[i]); if(prefs.getString(keys[i], "__missing__")!=values[i]) saved=false; }
  prefs.end();
  if(!saved){Serial.println("{\"type\":\"mqtt_config_error\"}");return;}
  Serial.println("{\"type\":\"mqtt_config_saved\",\"version\":\"2.0.0\"}");Serial.flush();delay(300);ESP.restart();
}
void setup(){
  Serial.begin(115200); Wire.begin(42,41);
  // Set the inactive latch before switching expander pins to outputs.
  ioReady=regWrite(1,offLatch)&&regWrite(3,0);
  for(uint8_t pin:inputs)pinMode(pin,INPUT_PULLUP);
  prefs.begin("ws-mqtt-v2",true); ssid=prefs.getString("ssid","");pass=prefs.getString("pass","");host=prefs.getString("host","");port=prefs.getString("port","1883").toInt();device=prefs.getString("device","");user=prefs.getString("user","");secret=prefs.getString("secret","");prefs.end();
  mqtt.setCallback(receive);mqtt.setSocketTimeout(2);mqtt.setKeepAlive(10);mqtt.setBufferSize(512);
  if(ssid.length()&&host.length()&&validId(device)){WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);WiFi.begin(ssid.c_str(),pass.c_str());mqtt.setServer(host.c_str(),port);}
}
void loop(){
  while(Serial.available()){char c=Serial.read();if(c=='\n'){if(!overflow)command(line);line="";overflow=false;}else if(c!='\r'){if(line.length()<1000&&!overflow)line+=c;else overflow=true;}}
  if(wasConnected && (WiFi.status()!=WL_CONNECTED||!mqtt.connected())){setOutputs(0);wasConnected=false;}
  if(WiFi.status()==WL_CONNECTED&&validId(device)&&!mqtt.connected()&&millis()-lastConnect>=5000){
    lastConnect=millis(); if(mqtt.connect(device.c_str(),user.isEmpty()?nullptr:user.c_str(),secret.isEmpty()?nullptr:secret.c_str(),statusTopic,0,false,"{\"online\":false}")){
      if (mqtt.subscribe(controlTopic,0)) { wasConnected=true; report(); } else mqtt.disconnect();
    }
  }
  if(WiFi.status()==WL_CONNECTED && !webStarted) startWeb();
  if(webStarted && WiFi.status()==WL_CONNECTED) web.handleClient();
  if(mqtt.connected()){mqtt.loop();if(millis()-lastReport>=1000){lastReport=millis();report();}}
  delay(10);
}
