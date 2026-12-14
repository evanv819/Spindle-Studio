#pragma once
#include "../model.h"
namespace spindle {
struct Images {
  uint16_t* vinyl;
  uint16_t* frames;
  uint16_t* thumb;
  uint16_t* still;
  uint16_t* frame(int i) const { return frames+i*FramePixels; }
};
// Only one quadrant of frames occupies PSRAM. Transpose in cache-sized
// tiles for 90/270 degrees. The vinyl outside the circle must stay fixed.
inline const uint16_t* orientedFrame(const Images& images,int angle,uint16_t* scratch) {
  const uint16_t* src=images.frame(angle%StoredAngles);
  int turn=angle/StoredAngles;
  if (!turn) return src;
  if (turn==2) {
    std::reverse_copy(src,src+FramePixels,scratch);
    return scratch;
  }
  constexpr int end=Label-1;
  for (int y=0;y<Label;y+=16) {
    for (int x=0;x<Label;x+=16) {
      for (int j=y;j<std::min(y+16,Label);++j) {
        int v=2*j-end;
        for (int i=x;i<std::min(x+16,Label);++i) {
          int u=2*i-end, d=j*Label+i;
          scratch[d]=u*u+v*v>=end*end ? src[d] :
            src[turn==1 ? (end-i)*Label+j : i*Label+end-j];
        }
      }
    }
  }
  return scratch;
}
void drawVinyl(uint16_t* vinyl,uint32_t accent=0x1ed760,bool edgesOnly=false);
const char* decode(const uint8_t* jpeg,int n,uint16_t* square, uint16_t* thumb);
void bakeFrame(const Images&, const uint16_t* square, int index);
}
