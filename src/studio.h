#pragma once
#include "model.h"
#include <cstdio>
namespace spindle {
constexpr int AlbumMode=5;
constexpr const char* Zones[]={
  "EST5EDT,M3.2.0,M11.1.0","CST6CDT,M3.2.0,M11.1.0","MST7MDT,M3.2.0,M11.1.0",
  "PST8PDT,M3.2.0,M11.1.0","MST7","HST10","GMT0BST,M3.5.0/1,M10.5.0",
  "CET-1CEST,M3.5.0,M10.5.0/3","JST-9","UTC0","AEST-10AEDT,M10.1.0,M4.1.0/3","IST-5:30"};
constexpr int ZoneCount=sizeof(Zones)/sizeof(*Zones);
struct Settings {
  uint8_t theme=AlbumMode,layout=0,light=65,rpm=15,zone=0;
  bool h24=false,celsius=false;
  uint16_t idle=60;
  int32_t lat=0,lon=0;  // hundredths of a degree, set only when a city is selected
  char place[64]{};
  bool valid() const {
    return theme<=AlbumMode && layout<=2 && light>=5 && light<=100 && rpm>=6 && rpm<=24 &&
      zone<ZoneCount && (idle==0 || idle==15 || idle==30 || idle==60 || idle==120 || idle==300)
      && lat>=-9000 && lat<=9000 && lon>=-18000 && lon<=18000 && !place[63];
  }
};
struct Desk {
  char ip[20]{},time[8]{},date[40]{},period[4]{},weather[48]{};
  uint32_t code=0;
  int battery=-1,mv=0;
  bool bluetooth=false;
};
struct Idle {
  uint32_t last=0;
  bool shown=false;
  void touch(uint32_t now){ last=now;shown=false; }
  bool tick(uint32_t now,int sec,bool active) {
    if (!sec || active) touch(now);
    else if (now-last>=uint32_t(sec)*1000) shown=true;
    return shown;
  }
};
// Typical single-cell discharge curve. No charging-state or fuel-gauge signal.
inline int batteryPercent(int mv) {
  if (mv<2800 || mv>4350) return -1;
  constexpr int x[]={3300,3500,3600,3670,3730,3770,3820,3870,3930,4000,4100,4200};
  constexpr int y[]={0,5,10,20,30,40,50,60,70,80,90,100};
  if (mv<=x[0]) return 0;
  for (int i=1;i<12;++i) if (mv<=x[i])
    return y[i-1]+((mv-x[i-1])*(y[i]-y[i-1])+(x[i]-x[i-1])/2)/(x[i]-x[i-1]);
  return 100;
}
inline const char* forecast(int code) {
  if (code==0) return "Clear";
  if (code==1) return "Mostly clear";
  if (code==2) return "Partly cloudy";
  if (code==3) return "Overcast";
  if (code==45 || code==48) return "Fog";
  if (code>=95) return "Thunderstorms";
  if ((code>=71 && code<=77) || code==85 || code==86) return "Snow";
  if (code>=51 && code<=57) return "Drizzle";
  return "Rain";
}
struct Theme {const char* name;uint32_t accent,top,glow,base;};
inline uint32_t blend(uint32_t a,uint32_t b,int factor){
  uint32_t c=0;
  for(int k:{0,8,16}) c|=((((a>>k)&255)*(255-factor)+((b>>k)&255)*factor)/255)<<k;
  return c;
}
// Build hue clusters from a small, uniform subset of the decoded thumbnail.
// Weight by chroma and reject letterboxing. Neutral covers get a silver tint.
inline Theme albumTheme(const uint16_t* pixels,int size) {
  struct Bin{int weight=0,r=0,g=0,b=0;} bins[18]{};
  int total=0;
  if(pixels) for (int y=2;y<size-2;y+=3) for (int x=2;x<size-2;x+=3){
    int p=pixels[y*size+x],r=(p>>11)*255/31,g=((p>>5)&63)*255/63,b=(p&31)*255/31;
    int hi=std::max({r,g,b}),lo=std::min({r,g,b}),diff=hi-lo;
    if (hi<42 || lo>221 || diff<23) continue;
    int hue=(hi==r ? (g-b)*60/diff : hi==g ? 120+(b-r)*60/diff : 240+(r-g)*60/diff);
    int w=diff*(hi+80)/255;
    auto& bin=bins[((hue+370)%360)/20];
    bin.weight+=w;bin.r+=w*r;bin.g+=w*g;bin.b+=w*b;total+=w;
  }
  Bin best{};
  for(auto& b:bins) if(b.weight>best.weight) best=b;
  uint32_t color=0xc6d5df;
  if (total>1600 && best.weight) {
    int top=std::max({best.r,best.g,best.b});
    auto channel=[top](int v){return uint32_t(25+int64_t(v)*230/top);};
    color=(channel(best.r)<<16)|(channel(best.g)<<8)|channel(best.b);
  }
  int lum=((color>>16)*54+((color>>8)&255)*183+(color&255)*19)>>8;
  uint32_t accent=blend(color,0xfffdfa,lum<95?105:lum<150?64:32);
  return {"Album",accent,blend(color,0x101521,136),blend(accent,0xffffff,104),blend(color,0x14181e,212)};
}
}
