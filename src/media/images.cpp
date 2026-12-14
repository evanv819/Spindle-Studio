#include "images.h"
#ifdef ARDUINO
#include <esp_heap_caps.h>
#define STBI_MALLOC(sz) heap_caps_malloc(sz,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)
#define STBI_REALLOC(p,sz) heap_caps_realloc(p,sz,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)
#define STBI_FREE(p) heap_caps_free(p)
#endif
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_SIMD
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_MAX_DIMENSIONS 512
#define STB_IMAGE_IMPLEMENTATION
#include "../../third_party/stb_image.h"

namespace spindle {
static uint16_t rgb(int r,int g,int b) { return ((r>>3)<<11) | ((g>>2)<<5) | (b>>3); }

// All lighting and groove work happens once, before starting the radios.
void drawVinyl(uint16_t* out,uint32_t accent,bool edgesOnly) {
  constexpr int edge=(Side-Label)/2;
  for (int y=0;y<Side;y++) for (int x=0;x<Side;x++) {
    // The worker reads this inner square. It stays neutral and symmetric.
    if (edgesOnly && x>=edge && x<Side-edge && y>=edge && y<Side-edge) continue;
    float u=x-205.5f, v=y-205.5f;
    float r=sqrtf(u*u+v*v);
    int tone=6;
    if (r<=195 && r>=89) {
      float beam=(0.82f*u-0.57f*v)/r;
      beam*=beam; beam*=beam; beam*=beam;
      int groove=(int(r*2)%7==0) ? 10 : int(r*2)%7<3 ? -3 : 0;
      tone=19+groove+int(beam*(28+groove));
      if ((r>125 && r<128) || (r>158 && r<161) || r>189 || r<106) tone=12+int(beam*12);
      if (fabsf(r-194)<0.8f || fabsf(r-102)<0.6f || fabsf(r-95)<0.6f) tone=48+int(beam*32);
    }
    float rim=std::clamp((r-134.f)/62.f,0.f,1.f);
    float glow=std::clamp((182.f-v-0.42f*u)/358.f,0.f,1.f);
    float tint=rim*(0.025f+glow*glow*(r>=189 ? 0.63f : 0.33f));
    int dark=tone-int(tone*0.38f*rim);
    out[y*Side+x]=rgb(dark+int(tint*((accent>>16)&255)),
                      dark+2+int(tint*((accent>>8)&255)),
                      dark+5+int(tint*(accent&255)));
  }
}

static void scale(const uint8_t* data,int w,int h,int side,uint16_t* out) {
  int crop=std::min(w,h);
  for (int y=0;y<side;y++) {
    int row=(h-crop)/2+(2*y+1)*crop/(2*side);
    for (int x=0;x<side;x++) {
      int col=(w-crop)/2+(2*x+1)*crop/(2*side);
      auto* p=data+3*(row*w+col);
      *out++=rgb(p[0],p[1],p[2]);
    }
  }
}

const char* decode(const uint8_t* jpeg, int n, uint16_t* square, uint16_t* thumb) {
  if (n<4 || jpeg[0]!=0xff || jpeg[1]!=0xd8) return "missing JPEG signature";
  int w=0,h=0,components=0;
  auto* data=stbi_load_from_memory(jpeg,n,&w,&h,&components,3);
  if (!data) return stbi_failure_reason() ? stbi_failure_reason() : "decode failed";
  scale(data,w,h,Label,square);
  scale(data,w,h,Thumb,thumb);
  stbi_image_free(data);
  return nullptr;
}

// Run only in the artwork worker. The square corners exactly match the
// stationary grooves, so the LVGL image can be an opaque RGB565 blit.
void bakeFrame(const Images& images,const uint16_t* square,int index) {
  float a=index*(6.28318530718f/Angles);
  int c=lroundf(cosf(a)*16384),s=lroundf(sinf(a)*16384);
  auto* out=images.frame(index);
  constexpr int edge=(Side-Label)/2;
  for (int y=0;y<Label;y++) {
    auto* bg=images.vinyl+(y+edge)*Side+edge;
    int v=2*y+1-Label;
    int sx=(Label<<14)+(1-Label)*c+v*s;
    int sy=(Label<<14)-(1-Label)*s+v*c;
    for (int x=0;x<Label;x++,sx+=2*c,sy-=2*s) {
      int u=2*x+1-Label;
      *out++ = u*u+v*v<(Label-1)*(Label-1) ? square[(sy>>15)*Label+(sx>>15)] : bg[x];
    }
  }
}
}
