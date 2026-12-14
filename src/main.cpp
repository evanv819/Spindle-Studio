#include <Arduino.h>
#include <Preferences.h>
#include "config.h"
#include "waveshare/Display_SPD2010.h"
#include "waveshare/PWR_Key.h"
#include "waveshare/LVGL_Driver.h"
#include "media/ams.h"
#include "media/voice.h"
#include "media/art.h"
#include "ui/screen.h"
#include "touch.h"
#include "desk.h"

using namespace spindle;
namespace {
Screen screen;
Preferences prefs;
Motor motor;
Player player;
Gesture gesture;
bool artEnabled=false, prefsOpen=false;
uint32_t lastReport=0, lastFrames=0, lastRotations=0;
uint32_t publishThemeAt=0;
bool unsaved=false;
Settings settings;
Idle idle;
Desk desk;
uint16_t* publishedThumb=nullptr;
bool artShown=false;
uint32_t lastSample=0;
void saveLater(uint32_t now) {unsaved=true;publishThemeAt=now+1500;}
int lastAngle=0;
uint8_t brightness=SPINDLE_BRIGHTNESS;
bool wakeTouch=false;
Voice lastVoice=Voice::Off;

[[noreturn]] void stop(const char* why) {
  for (;;) {
    Serial.printf("[boot] %s, halted. Internal=%u PSRAM=%u\n",why,
        unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)), ESP.getFreePsram());
    delay(2500);
  }
}
// USB resets can interrupt a touch transaction. Check a real register and
// retry while the expander wakes, instead of halting on a single address probe.
bool expanderReady() {
  for (int pass=0; pass<3; ++pass) {
    I2C_Init();
    Wire.setTimeOut(25);
    delay(50);
    for (int i=0;i<6;++i) {
      Wire.beginTransmission(TCA9554_ADDRESS);
      Wire.write(uint8_t(TCA9554_CONFIG_REG));
      uint8_t error=Wire.endTransmission(true);
      if (!error && Wire.requestFrom(uint8_t(TCA9554_ADDRESS),size_t(1))==1) {
        Wire.read();
        Serial.printf("[boot] TCA9554 ready, attempt %d\n",1+pass*6+i);
        return true;
      }
      Serial.printf("[boot] TCA9554 retry, I2C status %u\n",error);
      delay(60);
    }
    Wire.end();
    delay(50);
  }
  return false;
}

void updatePlayer(const Player& next) {
  // Reuse a loaded cover for consecutive tracks on the same album.
  bool different=strcmp(player.album,next.album) || strcmp(player.artist,next.artist)
    || (strcmp(player.title,next.title) && (!*next.album || !artReady()));
  player=next;
  screen.setPlayer(player);
  if (different && artEnabled) {
    screen.showArt(false);
    artShown=false;publishCover(nullptr);
    requestArt(player);
  }
}

#if SPINDLE_DEMO
void demo(Action a) {
  static int track=0;
  static const char* names[][3]={
    {"Get Lucky","Daft Punk","Random Access Memories"},
    {"Dreams","Fleetwood Mac","Rumours"},
    {"Time","Pink Floyd","The Dark Side of the Moon"}
  };
  Player p=player;
  uint32_t now=millis();
  if (a==Action::Toggle || a==Action::Play || a==Action::Pause) {
    p.elapsed=p.position(now);
    p.playing=a==Action::Toggle ? !p.playing : a==Action::Play;
    p.rate=p.playing ? 1 : 0;
  } else {
    if (a==Action::Next) track=(track+1)%3;
    if (a==Action::Previous) track=(track+2)%3;
    p.link=Link::Demo;
    p.update(2,2,names[track][0],now);
    p.update(2,0,names[track][1],now);
    p.update(2,1,names[track][2],now);
    p.elapsed=42;
    p.duration=246;
    p.rate=1;
    p.playing=true;
  }
  p.stamp=now;
  updatePlayer(p);
}
#endif

void act(Action a,uint32_t now) {
  if (a==Action::None) return;
  if (a==Action::Mic) { toggleVoice(); return; }
  if (a>=Action::LightOn && a<=Action::Darkest) {
    brightness=a==Action::LightOff ? 0 : a==Action::Darkest ? 30 : 100;
    Set_Backlight(brightness);
    return;
  }
  if ((a>=Action::Theme && a<=Action::Focus) || a==Action::Album) {
    if (a==Action::Album) screen.choose(AlbumMode,-1,now);
    else if (a==Action::Theme) screen.nextTheme(now);
    else if (a<=Action::Swatch4) screen.choose(int(a)-int(Action::Swatch0),-1,now);
    else screen.choose(-1,int(a)-int(Action::Vinyl),now);
    settings.theme=screen.themeIndex();settings.layout=screen.homeLayout();
    saveLater(now);lastSample=0;
    return;
  }
#if SPINDLE_DEMO
  demo(a);
#else
  if (player.link==Link::Ready) sendAms(a);
  else Serial.println("[AMS] controls require an active connection");
#endif
}
}

void setup() {
  Serial.begin(115200);
  PWR_Init();
  Serial.println("\nSpindle / Waveshare ESP32-S3-Touch-LCD-1.46");
  if (!psramFound()) stop("octal PSRAM unavailable, check qio_opi");
  Images images{};
  images.vinyl=(uint16_t*)ps_malloc(Side*Side*2);
  if (!images.vinyl) stop("no vinyl memory");
  if (wifiConfigured() || SPINDLE_DEMO) {
    images.frames=(uint16_t*)ps_malloc(CacheBytes);
    images.still=(uint16_t*)ps_malloc(FramePixels*2);
    images.thumb=(uint16_t*)ps_malloc(Thumb*Thumb*2);
  }
  if (!expanderReady()) stop("TCA9554 did not respond at 0x20 after retries");
  TCA9554PWR_Init(0x00);
  Backlight_Init();
  Set_Backlight(0);
  if (!LCD_Init()) stop("SPD2010 LCD/touch init failed");
  Wire.setClock(I2C_MASTER_FREQ_HZ);
  if (!Lvgl_Init()) stop("display/DMA allocation failed");
  drawVinyl(images.vinyl);
  prefsOpen=prefs.begin("spindle",false);
  settings.light=std::clamp(SPINDLE_BRIGHTNESS,5,100);
  settings.rpm=std::clamp(int(RPM+.5f),6,24);
  if (prefsOpen) {
    settings.layout=std::min(2,int(prefs.getUChar("home",0)));
    // New installs start with cover matching. Manual choices are saved below.
    Settings previous;
    if (prefs.getBytesLength("deskV1")==sizeof(previous) &&
        prefs.getBytes("deskV1",&previous,sizeof(previous))==sizeof(previous) && previous.valid())
      settings=previous;
  }
  if (!screen.begin(images,settings.theme,settings.layout)) stop("UI init failed");
  screen.setSpeed(settings.rpm);motor.setRPM(settings.rpm);
  publishedThumb=images.thumb;
  initDesk(settings,wifiConfigured());
  lv_refr_now(nullptr);
  brightness=settings.light;
  Set_Backlight(brightness);
  Serial.printf("[LCD] 412x412 QSPI 40 MHz, 2 x %d lines internal DMA, PSRAM=%u\n",
                SPINDLE_LINES,ESP.getPsramSize());
  if (!startTouch()) stop("cannot start touch task");
#if !SPINDLE_DEMO
  if (!startAms()) Serial.println("[AMS] could not start Bluetooth");
#endif
  artEnabled=startArt(images);
  if (!artEnabled) Serial.println("[art] PSRAM or task allocation failed, plain label only");
#if SPINDLE_DEMO
  Serial.println("[demo] local playback, Bluetooth disabled");
  demo(Action::None);
#endif
  lastReport=motor.last=millis();
  idle.touch(lastReport);
  lastFrames=Lvgl_Frames();
}

void loop() {
#if SPINDLE_DEMO
  if (player.position(millis())>=player.duration) demo(Action::Next);
#else
  Player latest;
  if (pollAms(latest)) updatePlayer(latest);
#endif
  if (artEnabled && artShown!=artReady()) {
    artShown=artReady();
    screen.showArt(artShown);
    publishCover(artShown?publishedThumb:nullptr);
    lastSample=0;
  }
  Settings next;
  if (readStudio(next)) {
    if(next.layout!=settings.layout || next.theme!=settings.theme) screen.choose(next.theme,next.layout,millis());
    if(next.rpm!=settings.rpm){screen.setSpeed(next.rpm);motor.setRPM(next.rpm);}
    if(next.light!=settings.light) {brightness=next.light;Set_Backlight(brightness);}
    settings=next;saveLater(millis());lastSample=0;
  }
  Contact c;
  while (nextContact(c)) {
    if (c.down && idle.shown) {
      wakeTouch=true;
      screen.showClock(false);
      lastSample=0;
    }
    idle.touch(c.time);
    if (!brightness && c.down) {
      brightness=settings.light;
      Set_Backlight(brightness);
      wakeTouch=true;
      int page=gesture.page;
      gesture={};
      gesture.page=page;
      gesture.offset=page*Side;
    }
    if (wakeTouch) { wakeTouch=c.down; continue; }
    act(gesture.input(c),c.time);
  }
  Voice v=voiceState();
  if (lastVoice!=v) { screen.setVoice(v); lastVoice=v; }
  act(takeSpeech(),millis());
  uint32_t now=millis();
  act(gesture.tick(now),now);
  if (idle.shown && player.playing) gesture={};
  if(idle.tick(now,settings.idle,!desk.time[0] || player.playing || gesture.held || gesture.settling || v==Voice::Listening)!=screen.clockVisible()) {
    screen.showClock(idle.shown);
    lastSample=0;
  }
  if(!lastSample || now-lastSample>=1000) {
    deskSample(desk,settings,player,screen.accent(),idle.shown);
    screen.deskUpdate(desk);
    lastSample=now;
  }
  if (unsaved && int32_t(now-publishThemeAt)>=0) {
    if (prefsOpen) {
      if(prefs.putBytes("deskV1",&settings,sizeof(settings))!=sizeof(settings))
        Serial.println("[studio] preferences write failed");
    }
    unsaved=false;
  }
  int frame=availableAngle(motor.tick(now,player.playing));
  if (!idle.shown && frame!=lastAngle && !gesture.offset && !screen.homeLayout()) Lvgl_Mark_Rotation();
  lastAngle=frame;
  screen.render(player,gesture,lastAngle,now);
  // Begin a swipe transfer immediately rather than waiting for a refresh tick.
  if (gesture.dragging || gesture.settling) lv_timer_ready(lv_disp_get_default()->refr_timer);
  lv_timer_handler();
  if (now-lastReport>=3000) {
    uint32_t frames=Lvgl_Frames();
    float fps=(frames-lastFrames)*1000.f/(now-lastReport);
    uint32_t rotations=Lvgl_Rotations();
    float spinFps=(rotations-lastRotations)*1000.f/(now-lastReport);
    lastRotations=rotations;
    Serial.printf("[LCD] %.1f fps, %.1f spin fps (%lu DMA-complete refreshes / %lu ms) %s %s, %.2f RPM target, art=%s internal=%u PSRAM=%u\n",
      fps,spinFps,frames-lastFrames,now-lastReport,idle.shown?"clock":gesture.dragging||gesture.settling?"swipe":gesture.page==3?"studio":gesture.page==2?"customize":gesture.page?"controls":screen.homeLayout()==2?"focus":screen.homeLayout()==1?"sleeve":"vinyl",
      player.playing?"playing":"paused",motor.speed*settings.rpm,artReady()?"ready":"plain",
      unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),ESP.getFreePsram());
    lastReport=now; lastFrames=frames;
  }
  delay(1);
}
