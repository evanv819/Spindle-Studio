#pragma once
#include "images.h"
namespace spindle {
// Original illustrated dusk landscape with an off-center sun.
inline void sampleCover(uint16_t* square,uint16_t* thumb,int variant) {
  for (int side : {Label,Thumb}) {
    auto* dest=side==Label ? square : thumb;
    for (int y=0;y<side;y++) for (int x=0;x<side;x++) {
      int u=x*188/side, v=y*188/side;
      int r=std::min(255,114+v*2),g=69+v*2/3,b=117-v/3;
      int grain=int(((u*31713u+v*9319u+u*v*113u)^(u<<3))%13)-6;
      if ((u-123)*(u-123)+(v-66)*(v-66)<27*27) { r=255;g=232;b=164; }
      if (v>99-abs(u-128)*.19+6*sinf(u*.08f)) { r=201;g=84;b=74; }
      if (v>111-abs(u-105)*.31+7*sinf(u*.058f)) {r=121;g=51;b=78;}
      if (v>118-abs(u-100)*.28+5*sinf(u*.073f)) {r=65;g=41;b=66;}
      if (v>119) {r=233-2*(v-119);g=123-(v-119);b=87;
        if (abs(u-123)<(4+v%9+(v-119)/5) && (v%3==0||v%7==0)){r=255;g=204;b=122;}
      }
      if (v>164-abs(u-114)*.50+5*sinf(u*.061f)){r=41;g=32;b=58;}
      if (v>185-abs(u-77)*.55+5*sinf(u*.103f)){r=22;g=24;b=40;}
      uint32_t col=(std::clamp(r+grain,0,255)<<16)|(std::clamp(g+grain,0,255)<<8)|std::clamp(b+grain,0,255);
      for (int k=0;k<variant%3;++k) col=((col<<8)&0xffffff)|(col>>16);
      *dest++=uint16_t(((col>>8)&0xf800)|((col>>5)&0x7e0)|((col>>3)&0x1f));
    }
  }
}
}
