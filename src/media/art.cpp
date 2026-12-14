#include "art.h"
#include "../desk.h"
#include "cache.h"
#include "sample.h"
#include "config.h"
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_tls.h>
#include <atomic>

namespace spindle {
namespace {
constexpr int MaxJPEG=192*1024, MaxJSON=48*1024;
QueueHandle_t requests, jobs;
TaskHandle_t composer;
std::atomic<uint32_t> downloaded{0};
uint16_t *incoming,*incomingThumb;
Images images;
std::atomic<uint32_t> wanted{0}, published{0};
uint8_t* body;
uint16_t* square;
static uint32_t lastApple;
CoverCache recent;
constexpr size_t Slots=8;
std::atomic<int> stride{1};
bool outdated(const Lookup& q) { return wanted.load()!=q.id; }
uint32_t joinStarted=0,lastConnect=0;
bool onNetwork=false;
uint8_t savedChannel=0;

void startNetwork() {
  Preferences prefs;
  if (prefs.begin("spindle",true)) {
    savedChannel=prefs.getUChar("channel",0);
    prefs.end();
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  joinStarted=lastConnect=millis();
  Serial.printf("[art] joining Wi-Fi, channel hint %u\n",savedChannel);
  // Hint the last working channel, without pinning a particular access point.
  WiFi.begin(WIFI_SSID,WIFI_PASSWORD,savedChannel);
}

bool serviceNetwork() {
  auto status=WiFi.status();
  if (status!=WL_CONNECTED) {
    if (onNetwork) {
      onNetwork=false;
      joinStarted=lastConnect=millis();
      Serial.println("[art] Wi-Fi link lost");
    }
    // Do not call begin() again on every song. Let association and DHCP
    // finish. If automatic reconnect stalls, nudge it using the same config.
    if (status!=WL_IDLE_STATUS && millis()-lastConnect>=8500) {
      Serial.printf("[art] waiting for Wi-Fi, status %d, retrying connection\n",int(status));
      WiFi.reconnect();
      lastConnect=millis();
    }
    return false;
  }
  if (!onNetwork) {
    onNetwork=true;
    Serial.printf("[art] Wi-Fi ready in %lu ms, RSSI %d dBm\n",millis()-joinStarted,int(WiFi.RSSI()));
    studioNetwork();
    uint8_t ch=WiFi.channel();
    if (ch && ch!=savedChannel) {
      Preferences prefs;
      if (prefs.begin("spindle",false)) {
        prefs.putUChar("channel",ch);
        prefs.end();
        savedChannel=ch;
      }
    }
  }
  return true;
}

bool network(const Lookup& q) {
  // This waits only in the HTTPS task. An incoming cache hit bypasses it.
  while (!outdated(q) && !serviceNetwork()) delay(50);
  if (outdated(q)) return false;
  // Certificate validity requires a real clock. Never disable verification.
  for (int i=0;i<140 && time(nullptr)<1735689600 && !outdated(q);++i) delay(40);
  if (outdated(q)) return false;
  if (time(nullptr)<1735689600) {
    Serial.println("[art] NTP timeout, cannot verify HTTPS dates");
    return false;
  }
  return true;
}

esp_err_t reportTls(esp_http_client_event_t* event) {
  if (event->event_id==HTTP_EVENT_DISCONNECTED && event->data) {
    int code=0, flags=0;
    auto err=esp_tls_get_and_clear_last_error((esp_tls_error_handle_t)event->data,&code,&flags);
    if (err!=ESP_OK || code || flags)
      Serial.printf("[art] transport %s, mbedTLS=-0x%x, certificate flags=0x%x\n",
                    esp_err_to_name(err),abs(code),flags);
  }
  return ESP_OK;
}

// esp_http_client_read removes HTTP chunk framing. Allow a missing
// Content-Length, but never trust it as a buffer size or accept a short body.
int get(const Lookup& q,const char* stage,const std::string& url,int limit) {
  if (outdated(q)) return 0;
  uint32_t began=millis();
  esp_http_client_config_t cfg{};
  cfg.url=url.c_str();
  cfg.event_handler=reportTls;
  cfg.crt_bundle_attach=esp_crt_bundle_attach;
  cfg.timeout_ms=3500;
  cfg.buffer_size=2048;
  cfg.buffer_size_tx=2048;
  cfg.user_agent="Spindle/1.0";
  auto c=esp_http_client_init(&cfg);
  if (!c) { Serial.printf("[art] %s HTTP allocation failed\n",stage); return 0; }
  esp_http_client_set_header(c,"Accept-Encoding","identity");
  esp_http_client_set_header(c,"Connection","close");
  esp_err_t err=esp_http_client_open(c,0);
  int total=0;
  if (err!=ESP_OK) {
    Serial.printf("[art] %s DNS/TCP/TLS failed: %s errno=%d, largest internal block=%u\n",
      stage,esp_err_to_name(err),esp_http_client_get_errno(c),
      unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)));
  } else {
    int64_t len=esp_http_client_fetch_headers(c);
    int status=esp_http_client_get_status_code(c);
    if (len<0 || status!=200 || len>limit) {
      Serial.printf("[art] %s HTTP %d, length %lld (limit %d)\n",stage,status,len,limit);
    } else {
      uint32_t start=millis();
      while (total<=limit && !outdated(q) && millis()-start<6500) {
        int got=esp_http_client_read(c,(char*)body+total,std::min(2048,limit+1-total));
        if (got<=0) break;
        total+=got;
        if (len>0 && total==len) break;
      }
      bool complete=len>0 ? total==len : esp_http_client_is_complete_data_received(c);
      if (!complete || !total || total>limit) {
        Serial.printf("[art] %s short/oversize/timeout: %d bytes, expected %lld\n",stage,total,len);
        total=0;
      }
    }
  }
  esp_http_client_cleanup(c);
  if (!outdated(q)) Serial.printf("[art] %s %d bytes in %lu ms\n",stage,total,millis()-began);
  return outdated(q) ? 0 : total;
}

bool fetch(const Lookup& q,bool apple) {
  const char* provider=apple?"iTunes":"Deezer";
  if (apple) {
    while (lastApple && millis()-lastApple<3100 && !outdated(q)) delay(50);
    if (outdated(q)) return false;
    lastApple=millis();
  }
  Serial.printf("[art] %s %s search\n",provider,q.byAlbum()?"album":"track");
  int size=get(q,provider,searchUrl(q,apple,SPINDLE_STORE),MaxJSON);
  if (!size) return false;
  std::string url;
  {
    // Zero-copy strings in body. Drop the document before opening JPEG TLS.
    JsonDocument doc;
    auto err=deserializeJson(doc,(char*)body,size);
    if (err) { Serial.printf("[art] %s JSON: %s\n",provider,err.c_str()); return false; }
    url=selectCover(q,apple,doc);
  }
  if (url.empty()) { Serial.printf("[art] %s no matching cover\n",provider); return false; }
  size=get(q,"cover",url,MaxJPEG);
  if (!size) return false;
  auto error=decode(body,size,incoming,incomingThumb);
  if (error) { Serial.printf("[art] %s JPEG: %s\n",provider,error); return false; }
  Serial.printf("[art] %s JPEG decoded (%d bytes), preparing rotations\n",provider,size);
  return true;
}

bool load(const Lookup& q) {
#if SPINDLE_DEMO
  if (!wifiConfigured()) {
    Serial.println("[demo] generating offline test pattern");
    sampleCover(incoming,incomingThumb,(q.id-1)%3);
    return true;
  }
#endif
  if (!network(q) || outdated(q)) return false;
  // Give Deezer the first try during the iTunes rate-limit window.
  bool appleFirst=!lastApple || millis()-lastApple>=3100;
  if (fetch(q,appleFirst) || (!outdated(q) && fetch(q,!appleFirst))) return true;
  if (q.byAlbum() && q.title[0] && !outdated(q) && strcmp(q.title,q.album)) {
    Lookup song=q;
    song.album[0]=0;
    return fetch(song,false) || (!outdated(q) && fetch(song,true));
  }
  return false;
}

// Never write an index already visible to the UI. Display the first
// decoded frame immediately, then fill the gaps between orientations.
void prepare(const Lookup& q,bool hit) {
  uint32_t began=millis();
  int previous=StoredAngles+1;
  for (int step : {StoredAngles,6,2,1}) {
    for (int i=0;i<StoredAngles;i+=step) {
      if (outdated(q)) return;
      if (previous<=StoredAngles && i%previous==0) continue;
      bakeFrame(images,square,i);
      if ((i%8)==7) delay(1);
    }
    if (outdated(q)) return;
    stride.store(step);
    if (step==StoredAngles) {
      published.store(q.id);
      Serial.printf("[art] %s first frame in %lu ms since metadata\n",hit?"cache hit":"download",millis()-q.since);
      if (!hit) recent.remember(q,square,images.thumb);
    }
    previous=step;
  }
  Serial.printf("[art] ready, rotations %lu ms, stack low-water %u bytes\n",
                millis()-began,unsigned(uxTaskGetStackHighWaterMark(nullptr)));
}

// Sole owner of the cover cache and rotation buffers. A new selection wakes
// this task even when the network task is in a blocking DNS/TLS operation.
void compose(void*) {
  Lookup q{};
  for (;;) {
    ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    if (xQueueReceive(requests,&q,0)) {
      while (xQueueReceive(requests,&q,pdMS_TO_TICKS(65))) {}
      if (!q.artist[0] || !q.term()[0] || outdated(q)) continue;
      if (recent.restore(q,square,images.thumb)) prepare(q,true);
      else xQueueOverwrite(jobs,&q);
    } else if (q.id && !outdated(q) && downloaded.load()==q.id && published.load()!=q.id) {
      // Only this task submits network jobs. Until it submits the next one,
      // the published incoming buffers are immutable.
      memcpy(square,incoming,FramePixels*2);
      memcpy(images.thumb,incomingThumb,Thumb*Thumb*2);
      prepare(q,false);
    }
  }
}

void worker(void*) {
  if (wifiConfigured()) startNetwork();
  Lookup q;
  for (;;) {
    while (!xQueueReceive(jobs,&q,pdMS_TO_TICKS(100))) {
      if (wifiConfigured() && serviceNetwork()) {
        // Weather borrows the existing TLS task and bounded response buffer.
        // Skip stale results when a new album needs the network.
        char url[180];
        if(weatherRequest(url,sizeof(url))){
          Lookup weather{};
          weather.id=wanted.load();
          int len=get(weather,"weather",url,6144);
          if(len && !outdated(weather)){
            JsonDocument doc;
            if(!deserializeJson(doc,(char*)body,len)){
              auto c=doc["current"];
              if(c["temperature_2m"].is<float>() && c["weather_code"].is<int>())
                weatherResult(c["temperature_2m"].as<float>(),c["weather_code"].as<int>());
            }
          }
        }
      }
    }
    for (int attempt=0; attempt<3 && !outdated(q); ++attempt) {
      if (load(q)) {
        if (!outdated(q)) {
          downloaded.store(q.id);
          xTaskNotifyGive(composer);
        }
        break;
      }
      if (outdated(q)) break;
      int wait=attempt==0 ? 1 : attempt==1 ? 3 : 0;
      if (wait) Serial.printf("[art] retry in %d s\n",wait);
      else Serial.println("[art] failed after 3 attempts, keeping plain label");
      for (int i=0;i<wait*20 && !outdated(q);i++) delay(50);
    }
  }
}
}
bool wifiConfigured() { return *WIFI_SSID && strcmp(WIFI_SSID,"YOUR_WIFI_SSID"); }
bool startArt(Images img) {
  if (!wifiConfigured() && !SPINDLE_DEMO) {
    Serial.println("[art] disabled, set Wi-Fi in include/config.h");
    return true;
  }
  images=img;
  if (wifiConfigured()) body=(uint8_t*)ps_malloc(MaxJPEG+1);
  square=img.still;
  incoming=(uint16_t*)ps_malloc(FramePixels*2);
  incomingThumb=(uint16_t*)ps_malloc(Thumb*Thumb*2);
  auto* slots=(CoverEntry*)ps_calloc(Slots,sizeof(CoverEntry));
  recent.init(slots,Slots);
  if (!slots) Serial.println("[art] low PSRAM, recent cover cache disabled");
  requests=xQueueCreate(1,sizeof(Lookup));
  jobs=xQueueCreate(1,sizeof(Lookup));
  return img.frames && img.thumb && (body || !wifiConfigured()) && square && incoming &&
      incomingThumb && requests && jobs &&
      xTaskCreatePinnedToCore(compose,"covers",4608,nullptr,2,&composer,0)==pdPASS &&
      xTaskCreatePinnedToCore(worker,"art",14336,nullptr,1,nullptr,0)==pdPASS;
}
// Caller has already detached both LVGL images before allowing the worker
// to reuse the one frame cache. DMA only reads the internal draw buffers.
void requestArt(const Player& p) {
  if (!requests) return;
  Lookup q{};
  q.id=++wanted;
  q.since=millis();
  memcpy(q.artist,p.artist,TextSize);
  memcpy(q.album,p.album,TextSize);
  memcpy(q.title,p.title,TextSize);
  xQueueOverwrite(requests,&q);
  xTaskNotifyGive(composer);
}
int availableAngle(int requested) {
  if (!artReady()) return requested;
  int step=stride.load();
  return requested-requested%step;
}
bool artReady() { uint32_t id=wanted.load(); return id && published.load()==id; }
}
