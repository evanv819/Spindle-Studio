#include "desk.h"
#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include <esp_http_server.h>
#include <esp_random.h>
#include <atomic>
#include <ctime>
#include "studio_web.h"

namespace spindle {
namespace {
struct State {
  Settings s;
  uint32_t accent=0, art=0;
  int battery=-1,mv=0;
  bool linked=false,idle=false;
  uint32_t albumColor=0;
  bool playing=false;
  int position=0,duration=0;
  char title[TextSize]{},artist[TextSize]{};
};
struct Climate {
  int32_t lat=0,lon=0;
  uint32_t stamp=0;
  float c=0;
  int code=0;
};
QueueHandle_t reports=nullptr,edits=nullptr,observations=nullptr;
std::atomic<bool> serverUp{false};
std::atomic<uint32_t> version{0};
uint16_t* art=nullptr;
uint32_t coverColor=0x1ed760;
SemaphoreHandle_t artLock=nullptr;
bool retryImage=false;
const uint16_t* pending=nullptr;
constexpr size_t ArtBytes=Thumb*Thumb*2;
char pass[8]{};
std::atomic<int> currentZone{0};
Climate climateTarget{};
uint32_t retryAt=0;
uint32_t errors=0,lockedAt=0;
void headers(httpd_req_t* r) {
  httpd_resp_set_hdr(r,"Cache-Control","no-store");
  httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
  httpd_resp_set_hdr(r,"X-Content-Type-Options","nosniff");
  httpd_resp_set_hdr(r,"Referrer-Policy","no-referrer");
}
esp_err_t fail(httpd_req_t* r,const char* status) {
  httpd_resp_set_status(r,status);
  return httpd_resp_sendstr(r,"{}");
}
esp_err_t home(httpd_req_t* r) {
  headers(r);
  httpd_resp_set_type(r,"text/html; charset=utf-8");
  httpd_resp_set_hdr(r,"Content-Encoding","gzip");
  return httpd_resp_send(r,(const char*)studio_web,sizeof(studio_web));
}
bool allowed(httpd_req_t* r) {
  if (errors>=6) {
    if(millis()-lockedAt<30000) return false;
    errors=0;
  }
  char key[8]{};
  if(httpd_req_get_hdr_value_str(r,"X-Spindle-Code",key,sizeof(key))==ESP_OK &&
     strlen(key)==6 && !memcmp(key,pass,6)) {errors=0;return true;}
  if(++errors>=6) lockedAt=millis();
  return false;
}
esp_err_t image(httpd_req_t* r) {
  headers(r);
  if(!allowed(r)) return fail(r,"401 Unauthorized");
  if (!art || !artLock || !version.load()) return fail(r,"404 Not Found");
  auto tmp=(char*)ps_malloc(ArtBytes);
  if(!tmp) return fail(r,"503 Busy");
  xSemaphoreTake(artLock,portMAX_DELAY);
  memcpy(tmp,art,ArtBytes);
  xSemaphoreGive(artLock);
  httpd_resp_set_type(r,"application/octet-stream");
  auto result=httpd_resp_send(r,tmp,ArtBytes);
  free(tmp);
  return result;
}
bool update(JsonObjectConst data, Settings& s) {
  if (data.isNull() || !data.size()) return false;
  for (auto kv:data) {
    const char* k=kv.key().c_str();
    JsonVariantConst v=kv.value();
    if (!strcmp(k,"place")) {
      if(!v.is<const char*>() || strlen(v.as<const char*>())>=sizeof(s.place)) return false;
      strlcpy(s.place,v.as<const char*>(),sizeof(s.place));
      continue;
    }
    if(!v.is<int>()) return false;
    int x=v.as<int>();
    if(!strcmp(k,"lat")) s.lat=x;
    else if(!strcmp(k,"lon")) s.lon=x;
    else if(x<0 || x>300) return false;
    else if(!strcmp(k,"idle")) s.idle=x;
    else if(x>255) return false;
    else if(!strcmp(k,"theme")) s.theme=x;
    else if(!strcmp(k,"layout")) s.layout=x;
    else if(!strcmp(k,"light")) s.light=x;
    else if(!strcmp(k,"rpm")) s.rpm=x;
    else if(!strcmp(k,"zone")) s.zone=x;
    else if(!strcmp(k,"h24") && x<=1) s.h24=x;
    else if(!strcmp(k,"celsius") && x<=1) s.celsius=x;
    else return false;
  }
  return s.valid();
}
esp_err_t api(httpd_req_t* r) {
  headers(r);
  httpd_resp_set_type(r,"application/json");
  if(!allowed(r)) return fail(r,errors>=6?"429 Too Many Requests":"401 Unauthorized");
  State info{};
  if(!xQueuePeek(reports,&info,0)) return fail(r,"503 Busy");
  auto& s=info.s;
  JsonDocument j;
  if (r->method==HTTP_POST) {
    if(r->content_len==0 || r->content_len>512) return fail(r,"400 Bad Request");
    char in[513]; size_t n=0;
    while(n<r->content_len) {
      int got=httpd_req_recv(r,in+n,r->content_len-n);
      if (got<=0) return ESP_FAIL;
      n+=got;
    }
    if(deserializeJson(j,in,n) || !update(j.as<JsonObjectConst>(),s)) return fail(r,"400 Bad Request");
    if(!xQueueSend(edits,&s,0)) return fail(r,"503 Busy");
    return httpd_resp_sendstr(r,"{\"accepted\":true}");
  }
  j["theme"]=s.theme; j["layout"]=s.layout; j["light"]=s.light; j["rpm"]=s.rpm;
  j["idle"]=s.idle; j["h24"]=int(s.h24); j["zone"]=s.zone; j["celsius"]=int(s.celsius);
  j["place"]=s.place;j["lat"]=s.lat;j["lon"]=s.lon;
  j["playing"]=info.playing;j["position"]=info.position;j["duration"]=info.duration;
  j["albumColor"]=info.albumColor;
  j["accent"]=info.accent;j["battery"]=info.battery;j["mv"]=info.mv;j["linked"]=info.linked;
  j["asleep"]=info.idle;j["title"]=info.title;j["artist"]=info.artist;j["art"]=info.art;
  String out;serializeJson(j,out);
  return httpd_resp_send(r,out.c_str(),out.length());
}
void serve() {
  httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
  cfg.lru_purge_enable=true;
  cfg.max_open_sockets=3; cfg.stack_size=7168; cfg.core_id=0; cfg.task_priority=1;
  cfg.recv_wait_timeout=3;cfg.send_wait_timeout=3;
  httpd_handle_t server=nullptr;
  if(httpd_start(&server,&cfg)!=ESP_OK){Serial.println("[studio] server unavailable");return;}
  httpd_uri_t paths[]={{"/",HTTP_GET,home,nullptr},{"/api",HTTP_GET,api,nullptr},
                       {"/api",HTTP_POST,api,nullptr},{"/cover",HTTP_GET,image,nullptr}};
  for(auto& route:paths) if(httpd_register_uri_handler(server,&route)!=ESP_OK) {
    httpd_stop(server);Serial.println("[studio] route error");return;
  }
  serverUp=true;
  if(MDNS.begin("spindle")) MDNS.addService("http","tcp",80);
  Serial.println("[studio] ready, swipe to page four for address and code");
}
void sample(Desk& d){
  // Waveshare BAT_Driver, GPIO8 with the 3:1 divider and measured correction.
  static int filtered=0;
  int mv[9];
  for(int& v:mv) v=analogReadMilliVolts(8);
  std::sort(mv,mv+9);
  int raw=lroundf(mv[4]*3.f/.990476f);
  if(batteryPercent(raw)<0) {filtered=0;d.battery=-1;d.mv=0;return;}
  filtered=filtered?(filtered*3+raw+2)/4:raw;
  d.mv=filtered;d.battery=batteryPercent(filtered);
}
}
void initDesk(const Settings& s,bool online) {
  analogReadResolution(12);
  analogSetPinAttenuation(8,ADC_11db);
  setenv("TZ",Zones[s.zone],1);tzset();currentZone=s.zone;
  if(!online) return;
  snprintf(pass,sizeof(pass),"%06lu",(unsigned long)(100000+esp_random()%900000));
  reports=xQueueCreate(1,sizeof(State));edits=xQueueCreate(1,sizeof(Settings));
  observations=xQueueCreate(1,sizeof(Climate));
  art=(uint16_t*)ps_malloc(ArtBytes);artLock=xSemaphoreCreateMutex();
}
void studioNetwork(){
  configTzTime(Zones[currentZone.load()],"time.apple.com","pool.ntp.org","time.google.com");
  if(reports && edits && !serverUp) serve();
}
bool readStudio(Settings& s){return edits && xQueueReceive(edits,&s,0)==pdTRUE;}
void publishCover(const uint16_t* pixels){
  if(!art || !artLock) return;
  retryImage=false;
  if(!pixels) {version.store(0);pending=nullptr;return;}
  if(!xSemaphoreTake(artLock,0)){pending=pixels; retryImage=true;return;}
  coverColor=albumTheme(pixels,Thumb).accent;
  memcpy(art,pixels,ArtBytes);
  xSemaphoreGive(artLock);
  static uint32_t sequence=0;version.store(++sequence);
}
void deskSample(Desk& d,const Settings& s,const Player& p,uint32_t accent,bool asleep) {
  static uint32_t measured=0;
  if(retryImage) publishCover(pending);
  if(!measured || millis()-measured>=5000) {sample(d);measured=millis();}
  d.bluetooth=p.link==Link::Ready;
  d.ip[0]=0;
  if (serverUp && WiFi.status()==WL_CONNECTED) {
    auto addr=WiFi.localIP();
    snprintf(d.ip,sizeof(d.ip),"%d.%d.%d.%d",addr[0],addr[1],addr[2],addr[3]);
    d.code=atoi(pass);
  }
  if(currentZone!=s.zone){setenv("TZ",Zones[s.zone],1);tzset();currentZone=s.zone;}
  time_t now=time(nullptr);
  if(now>1735689600) {
    tm t{};localtime_r(&now,&t);
    snprintf(d.time,sizeof(d.time),s.h24?"%02d:%02d":"%d:%02d",s.h24?t.tm_hour:1+(t.tm_hour+11)%12,t.tm_min);
    strftime(d.date,sizeof(d.date),"%a, %b %d",&t);
    strlcpy(d.period,s.h24?"":t.tm_hour<12?"AM":"PM",sizeof(d.period));
  }
  Climate w;
  d.weather[0]=0;
  if(*s.place && observations && xQueuePeek(observations,&w,0) && w.lat==s.lat && w.lon==s.lon &&
      millis()-w.stamp<5400000)
    snprintf(d.weather,sizeof(d.weather),"%d°%c   /   %s",int(lroundf(s.celsius?w.c:1.8f*w.c+32)),s.celsius?'C':'F',forecast(w.code));
  if (reports) {
    State info{s,accent,version.load(),d.battery,d.mv,d.bluetooth,asleep};
    info.albumColor=coverColor;info.playing=p.playing;info.position=int(p.position(millis()));info.duration=int(p.duration);
    strlcpy(info.title,p.title,sizeof(info.title));strlcpy(info.artist,p.artist,sizeof(info.artist));
    xQueueOverwrite(reports,&info);
  }
}
bool weatherRequest(char* url,size_t cap){
  if(!reports || !observations || time(nullptr)<1735689600) return false;
  State item;
  if(!xQueuePeek(reports,&item,0) || !*item.s.place) return false;
  Settings& s=item.s;
  if(climateTarget.lat!=s.lat || climateTarget.lon!=s.lon){climateTarget.lat=s.lat;climateTarget.lon=s.lon;retryAt=0;}
  if(retryAt && int32_t(millis()-retryAt)<0) return false;
  retryAt=millis()+180000;
  snprintf(url,cap,"https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code",s.lat/100.,s.lon/100.);
  return true;
}
void weatherResult(float c,int code){
  if(!std::isfinite(c) || c< -95 || c>65 || code<0 || code>99) return;
  climateTarget.c=c;climateTarget.code=code;climateTarget.stamp=millis();
  xQueueOverwrite(observations,&climateTarget);retryAt=millis()+1800000;
}
}
