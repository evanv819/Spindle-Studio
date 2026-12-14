#pragma once
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include "tuning.h"

namespace spindle {
constexpr int Side = 412, Label = 188, Thumb = 116, Angles = 144;
constexpr int StoredAngles = Angles/4;
constexpr float TurnMs = SPINDLE_TURN_MS;
static_assert(TurnMs >= 1000 && TurnMs <= 30000);
constexpr float RPM = 60000.f/TurnMs;
constexpr size_t FramePixels = Label * Label;
constexpr size_t CacheBytes = StoredAngles * FramePixels * sizeof(uint16_t);
constexpr int ControlY = 309;
constexpr int ControlX[] = {104,206,308};
constexpr int Radius[] = {39,46,39};
constexpr int TextSize = 192;

enum class Link : uint8_t { Waiting, Pairing, Discovering, Ready, Demo };
enum class Action : uint8_t { Play=0, Pause=1, Toggle=2, Next=3, Previous=4, Theme, Swatch0, Swatch1, Swatch2, Swatch3, Swatch4, Vinyl, Sleeve, Focus, Mic, Album, LightOn, LightOff, Brightest, Darkest, None };

inline void copyText(char (&to)[TextSize], const uint8_t* data, size_t n) {
  n = std::min(n, size_t(TextSize-1));
  // Discard a trailing partial UTF-8 character.
  if (n) {
    size_t i=n-1;
    while (i && (data[i] & 0xc0)==0x80) --i;
    size_t bytes = data[i]<128 ? 1 : data[i]<224 ? 2 : data[i]<240 ? 3 : 4;
    if (n-i<bytes) n=i;
  }
  if (n) memcpy(to,data,n);
  to[n]=0;
}

struct Player {
  Link link = Link::Waiting;
  char title[TextSize]{}, artist[TextSize]{}, album[TextSize]{};
  float duration = 0, elapsed = 0, rate = 0;
  uint32_t stamp = 0;
  bool playing = false;

  float position(uint32_t now) const {
    float p = std::max(0.f, elapsed + (now-stamp)*0.001f*rate);
    return duration>0 ? std::min(p,duration) : p;
  }
  bool update(uint8_t entity,uint8_t attr,const char* value,uint32_t now) {
    if (entity==2 && attr<3) {
      auto& out = attr==0 ? artist : attr==1 ? album : title;
      copyText(out,(const uint8_t*)value,strlen(value));
      return true;
    }
    char* end;
    if (entity==2 && attr==3) {
      float d = strtof(value,&end);
      if (*end || !std::isfinite(d) || d<0 || d>8640000) return false;
      duration=d;
      return true;
    }
    if (entity!=0 || attr!=1) return false;
    if (!*value) { playing=false; rate=elapsed=0; stamp=now; return true; }
    long state=strtol(value,&end,10);
    if (end==value || *end!=',' || state<0 || state>3) return false;
    value=end+1;
    float r = strtof(value,&end);
    if (end==value || *end!=',' || !std::isfinite(r) || fabsf(r)>100) return false;
    value=end+1;
    float p = strtof(value,&end);
    if (value==end || *end || !std::isfinite(p) || fabsf(p)>8640000) return false;
    elapsed=std::max(0.f,p);
    playing=state!=0;
    rate=playing ? r : 0.f;
    stamp=now;
    return true;
  }
};

// Integrate a linear speed ramp in real time. One turn takes TurnMs
// at speed, even if a render deadline was missed or millis() rolls over.
struct Motor {
  uint32_t last = 0;
  float speed=0,phase=0,turn=TurnMs;
  void setRPM(int rpm) {
    float next=60000.f/std::clamp(rpm,6,24);
    phase=phase*next/turn; turn=next;
  }
  int tick(uint32_t now, bool running) {
    float dt = now-last;
    last=now;
    float target=running ? 1.f : 0.f;
    float ramp=running ? 360.f : 1100.f;
    float span=std::min(dt,ramp*fabsf(target-speed));
    float next = span<dt ? target : speed+(running ? span : -span)/ramp;
    phase=fmodf(phase+span*(speed+next)*0.5f+(dt-span)*target,turn);
    speed=next;
    return int((phase*Angles)/turn) % Angles;
  }
};

struct Contact { int16_t x,y; bool down; uint32_t time; };
inline int hit(int x, int y) {
  for (int i=0;i<3;++i) {
    int dx=x-ControlX[i],dy=y-ControlY;
    if (dx*dx+dy*dy<=Radius[i]*Radius[i]) return i;
  }
  return -1;
}

enum class Voice : uint8_t { Off, Starting, Armed, Listening, Failed };
constexpr int ColorY=117, LayoutY=216, VoiceY=319;
constexpr int colorX(int i) { return 62+i*72; }
constexpr int layoutX(int i) { return 94+i*112; }
inline int optionHit(int x,int y) {
  for (int i=0;i<5;++i)
    if (abs(x-colorX(i))<=31 && abs(y-ColorY)<=31) return i;
  for (int i=0;i<3;++i)
    if (abs(x-layoutX(i))<=50 && abs(y-LayoutY)<=45) return i+5;
  if (abs(y-VoiceY)<=32) {
    if (x>=66 && x<208) return 9;
    if (x>=222 && x<346) return 8;
  }
  return -1;
}
inline int target(int page,int x,int y) {
  return page==1 ? hit(x,y) : page==2 ? optionHit(x,y) : -1;
}
struct Gesture {
  int offset=0, page=0, pressed=-1;
  bool held=false, dragging=false, settling=false;
  int x=0, y=0, from=0, travel=0, settleMs=120;
  uint32_t start=0, snap=0;
  bool longFired=false;
  Action tick(uint32_t now) {
    if (settling) {
      float t=std::min(1.f,(now-snap)/float(settleMs));
      int end=page*Side;
      offset=end+int(roundf((from-end)*(1-t)*(1-t)*(1-t)));
      if (offset==end) settling=false;
    }
    if (held && !dragging && !page && !longFired && travel<14 && now-start>=850) {
      longFired=true;
      return Action::Theme;
    }
    return Action::None;
  }
  Action input(Contact c) {
    if (!held && c.down) {
      x=c.x; y=c.y; start=c.time; travel=0; from=offset;
      held=true; dragging=settling; settling=false; longFired=false;
      pressed=!dragging ? target(page,x,y) : -1;
    } else if (held) {
      int dx=c.x-x, dy=c.y-y;
      travel=std::max(travel,std::max(abs(dx),abs(dy)));
      if (!longFired && abs(dx)>6 && abs(dx)>abs(dy)) dragging=true;
      if (dragging) offset=std::clamp(from-dx,0,3*Side);
      if (dragging || travel>22 || target(page,c.x,c.y)!=pressed) pressed=-1;
      if (!c.down) {
        held=false;
        int i=pressed; pressed=-1;
        if (dragging) {
          bool flick=abs(dx)>=44 && c.time-start<320;
          page=flick ? std::clamp((from+Side/2)/Side+(dx<0 ? 1 : -1),0,3) : (offset+Side/2)/Side;
          settleMs=std::clamp(65+abs(page*Side-offset)/5,75,125);
          from=offset; snap=c.time; settling=true; dragging=false;
        } else if (i>=0 && page && !longFired) {
          if (page==2) return Action(int(Action::Swatch0)+i);
          return i==0 ? Action::Previous : i==1 ? Action::Toggle : Action::Next;
        } else if (!page && !longFired && travel<14 && c.time-start>=850) {
          return Action::Theme;
        }
      }
    }
    return Action::None;
  }
};
}
