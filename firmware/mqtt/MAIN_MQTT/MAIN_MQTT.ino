#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <Preferences.h>
#include <PubSubClient.h>

// Pin map follows the Waveshare board documentation and existing STA drivers.
static const uint8_t inputs[] = {4,5,6,7,8,9,10,11};
static const uint8_t expander = 0x20;
Preferences prefs;
WiFiClient net;
PubSubClient mqtt(net);
String ssid, pass, host, device, user, secret, line;
uint16_t port = 1883;
uint8_t outputs = 0;
bool ioReady = false, overflow = false, wasConnected = false;
uint32_t lastConnect = 0, lastReport = 0;
String topic(const String &suffix) { return "waveshare/" + device + "/" + suffix; }
bool regWrite(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(expander); Wire.write(reg); Wire.write(value);
  return Wire.endTransmission() == 0;
}
bool setOutputs(uint8_t mask) {
  if (!ioReady || !regWrite(1,mask)) return false;
  outputs = mask; return true;
}
void report() {
  if (!mqtt.connected()) return;
  for (int i=0;i<8;i++) {
    mqtt.publish(topic("di/"+String(i+1)+"/state").c_str(), digitalRead(inputs[i]) ? "1" : "0", true);
    mqtt.publish(topic("do/"+String(i+1)+"/state").c_str(), !ioReady ? "unknown" : ((outputs & (1<<i)) ? "1" : "0"), true);
  }
}
void receive(char *name, byte *payload, unsigned int length) {
  if (length != 1 || (payload[0]!='0' && payload[0]!='1')) return;
  for (int i=0;i<8;i++) if (topic("do/"+String(i+1)+"/set") == name) {
    uint8_t mask = payload[0]=='1' ? outputs | (1<<i) : outputs & ~(1<<i);
    if (!setOutputs(mask)) { ioReady=false; regWrite(1,0); }
    report(); return;
  }
}
int nibble(char c) { if(c>='0'&&c<='9') return c-'0'; if(c>='a'&&c<='f') return c-'a'+10; if(c>='A'&&c<='F') return c-'A'+10; return -1; }
bool decode(const String &s,String &out) {
  out=""; if(s.length()%2) return false;
  for(size_t i=0;i<s.length();i+=2){ int a=nibble(s[i]),b=nibble(s[i+1]); if(a<0||b<0||(!a&&!b))return false; out+=(char)(a*16+b); } return true;
}
bool validId(const String &s){ if(!s.length()||s.length()>48)return false; for(size_t i=0;i<s.length();i++){ char c=s[i]; if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_')) return false; } return true; }
void command(const String &s) {
  if(s=="MQTT_STATUS") {
    Serial.printf("{\"type\":\"mqtt_status\",\"wifi\":%s,\"mqtt\":%s,\"io\":%s,\"ip\":\"%s\",\"device\":\"%s\",\"port\":%u,\"code\":%d}\n",WiFi.status()==WL_CONNECTED?"true":"false",mqtt.connected()?"true":"false",ioReady?"true":"false",WiFi.localIP().toString().c_str(),device.c_str(),(unsigned)port,mqtt.state()); return;
  }
  if(!s.startsWith("MQTT_CONFIG|")) return;
  String values[7]; int start=12; bool ok=true;
  for(int i=0;i<7;i++){ int end=s.indexOf('|',start); if(i==6){ if(end>=0)ok=false; end=s.length(); } if(end<0){ok=false;break;} if(!decode(s.substring(start,end),values[i]))ok=false; start=end+1; }
  IPAddress addr; long p=values[3].toInt();
  ok=ok&&values[0].length()>0&&values[0].length()<=32&&(values[1].isEmpty()||(values[1].length()>=8&&values[1].length()<=63))&&addr.fromString(values[2])&&addr[0]!=127&&addr[0]!=0&&p>=1&&p<=65535&&validId(values[4])&&values[5].length()>0&&values[5].length()<=64&&values[6].length()>0&&values[6].length()<=128;
  if(!ok){Serial.println("{\"type\":\"mqtt_config_error\"}");return;}
  setOutputs(0);
  if(mqtt.connected()){mqtt.publish(topic("status").c_str(),"offline",true);mqtt.disconnect();}
  if(!prefs.begin("ws-mqtt",false)){Serial.println("{\"type\":\"mqtt_config_error\"}");return;}
  const char *keys[]={"ssid","pass","host","port","device","user","secret"};
  for(int i=0;i<7;i++)prefs.putString(keys[i],values[i]); prefs.end();
  Serial.println("{\"type\":\"mqtt_config_saved\"}");Serial.flush();delay(300);ESP.restart();
}
void setup(){
  Serial.begin(115200); Wire.begin(42,41);
  // Set the output latch low before switching expander pins to outputs.
  ioReady=regWrite(1,0)&&regWrite(3,0);
  for(uint8_t pin:inputs)pinMode(pin,INPUT_PULLUP);
  prefs.begin("ws-mqtt",true); ssid=prefs.getString("ssid","");pass=prefs.getString("pass","");host=prefs.getString("host","");port=prefs.getString("port","1883").toInt();device=prefs.getString("device","");user=prefs.getString("user","");secret=prefs.getString("secret","");prefs.end();
  mqtt.setCallback(receive);mqtt.setSocketTimeout(2);mqtt.setKeepAlive(10);mqtt.setBufferSize(512);
  if(ssid.length()&&host.length()&&validId(device)){WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);WiFi.begin(ssid.c_str(),pass.c_str());mqtt.setServer(host.c_str(),port);}
}
void loop(){
  while(Serial.available()){char c=Serial.read();if(c=='\n'){if(!overflow)command(line);line="";overflow=false;}else if(c!='\r'){if(line.length()<1000&&!overflow)line+=c;else overflow=true;}}
  if(wasConnected && (WiFi.status()!=WL_CONNECTED||!mqtt.connected())){setOutputs(0);wasConnected=false;}
  if(WiFi.status()==WL_CONNECTED&&validId(device)&&!mqtt.connected()&&millis()-lastConnect>=5000){
    lastConnect=millis(); String client="ws-"+String((uint32_t)ESP.getEfuseMac(),HEX);
    if(mqtt.connect(client.c_str(),user.c_str(),secret.c_str(),topic("status").c_str(),1,true,"offline")){
      wasConnected=true;mqtt.publish(topic("status").c_str(),"online",true);mqtt.subscribe(topic("do/+/set").c_str());report();
    }
  }
  if(mqtt.connected()){mqtt.loop();if(millis()-lastReport>=1000){lastReport=millis();report();}}
  delay(10);
}
