#include "ui/screen.h"
#include "media/cache.h"
#include "media/sample.h"
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <vector>
#include <iostream>
using namespace spindle;

static void checkModel() {
  Player p;
  assert(p.update(0,1,"1,1.25,12.5",1000));
  assert(p.playing && p.position(3000)==15.f);
  assert(p.update(2,3,"14.75",0) && p.position(3000)==14.75f);
  assert(p.update(0,1,"0,1,7",3500) && !p.playing && p.position(6000)==7);
  assert(!p.update(0,1,"0,nan,7",0) && !p.update(0,1,"2,1,",0));
  assert(!p.update(2,3,"-3",0) && !p.update(2,3,"Inf",0));
  assert(p.update(2,0,"Música",0) && !strcmp(p.artist,"Música"));
  assert(p.update(2,1,"Album",0) && !strcmp(p.album,"Album"));
  assert(p.update(2,2,"Title",0) && !strcmp(p.title,"Title"));
  char clipped[TextSize]{};
  copyText(clipped,(const uint8_t*)"Música",2);
  assert(!strcmp(clipped,"M"));
  Motor m;
  m.speed=1;
  for (uint32_t i=0;i<8000;i+=5) assert(m.tick(i,true)==int((i%4000)*Angles/4000));
  assert(m.tick(8000,true)==0 && RPM==15.f);
  m.tick(8550,false);
  assert(fabsf(m.speed-.5f)<.001f);
  m.tick(9100,false);
  float stopped=m.phase;
  m.tick(10200,false);
  assert(stopped==m.phase && m.speed==0);
  m.last=UINT32_MAX-99; m.phase=0; m.speed=1;
  assert(m.tick(100,true)==7);
  std::cout<<"PASS AMS fields, timing, truncation, motor and rollover\n";
}

static void checkTouch() {
  Gesture g;
  g.input({360,196,true,0});
  assert(g.input({158,200,true,90})==Action::None && g.offset==202);
  g.input({106,200,false,130});
  g.tick(255);
  assert(g.offset==Side && g.page==1);
  Action actions[]={Action::Previous,Action::Toggle,Action::Next};
  for (int i=0;i<3;i++) {
    for (int j : {-30,0,30}) {
      int16_t x=ControlX[i]+j;
      g.input({x,ControlY,true,400});
      assert(g.tick(1500)==Action::None);
      assert(g.input({x,ControlY,false,1600})==actions[i]);
    }
  }
  assert(hit(151,309)==-1 && hit(261,309)==-1);
  g.input({206,309,true,2000});
  g.input({332,314,true,2100});
  assert(g.input({332,314,false,2120})==Action::None);
  g.tick(2400);
  assert(g.offset==0);
  g.input({120,100,true,2500});
  assert(g.tick(3349)==Action::None);
  assert(g.tick(3350)==Action::Theme && g.tick(3400)==Action::None);
  assert(g.input({120,100,false,3410})==Action::None);
  g.input({340,220,true,3500}); g.input({80,220,false,3650}); g.tick(3900);
  g.input({340,220,true,4000}); g.input({80,220,false,4150}); g.tick(4400);
  assert(g.page==2 && g.offset==2*Side);
  auto tap=[&](int16_t x,int16_t y) {
    g.input({x,y,true,4600});
    return g.input({x,y,false,4670});
  };
  for (int i=0;i<5;i++) assert(tap(colorX(i),ColorY)==Action(int(Action::Swatch0)+i));
  for (int i=0;i<3;i++) assert(tap(layoutX(i),LayoutY)==Action(int(Action::Vinyl)+i));
  assert(tap(283,VoiceY)==Action::Mic && tap(138,VoiceY)==Action::Album && tap(206,273)==Action::None);
  g.input({140,VoiceY,true,4800});
  assert(g.input({290,VoiceY,false,4900})==Action::None);
  g.tick(5300); assert(g.page==1 && g.offset==Side);
  std::cout<<"PASS touch targets, gaps, direct drag, swipe cancellation, long press\n";
}

static std::string readFile(const std::string& path) {
  std::ifstream in(path,std::ios::binary);
  assert(in.good());
  return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
static void checkSearch() {
  assert(encode("A+B & CD")=="A%2BB+%26+CD");
  Lookup q{1,"DJ","A+B","Track"};
  JsonDocument doc;
  assert(!deserializeJson(doc,R"({"results":[
    {"artistName":"Wrong","collectionName":"A+B","artworkUrl100":"https://wrong"},
    {"artistName":"DJ","collectionName":"A+B","artworkUrl100":"https://test/100x100bb.jpg"}]})"));
  assert(selectCover(q,true,doc)=="https://test/200x200bb.jpg");
  q.album[0]=0;
  assert(searchUrl(q,false,"US")=="https://api.deezer.com/search?q=DJ+Track&limit=5");
  assert(!deserializeJson(doc,R"({"data":[{"artist":{"name":"DJ"},"title":"Track","album":{"cover_medium":"https://test"}}]})"));
  assert(selectCover(q,false,doc)=="https://test");
  assert(cleanTerm("Artist - Topic",true)=="Artist");
  assert(cleanTerm("Song (Official Video)",false)=="Song");
  assert(cleanTerm("Song (Live)",false)=="Song (Live)");
  std::cout<<"PASS search encoding, matching, album and song queries\n";
}

static lv_color_t lcd[Side*Side], dma1[Side*24],dma2[Side*24];
static int pixels;
static void flush(lv_disp_drv_t* driver,const lv_area_t* area,lv_color_t* data) {
  int width=lv_area_get_width(area);
  assert(!(width%4) && !(area->x1%4));
  assert(width*lv_area_get_height(area)<=Side*24);
  for (int y=area->y1;y<=area->y2;y++) {
    memcpy(lcd+y*Side+area->x1,data,width*2);
    data+=width;
    pixels+=width;
  }
  lv_disp_flush_ready(driver);
}
static void save(const char* name) {
  // A portable bitmap of the LVGL framebuffer, masked to the round glass.
  std::ofstream out(std::string(name)+".ppm",std::ios::binary);
  out<<"P6\n412 412\n255\n";
  for (int y=0;y<Side;y++) for (int x=0;x<Side;x++) {
    int x2=2*x-411,y2=2*y-411;
    auto rgb=lv_color_to32(lcd[y*Side+x]);
    if (x2*x2+y2*y2>412*412) rgb=0x161821;
    out.put(char(rgb>>16)); out.put(char(rgb>>8)); out.put(char(rgb));
  }
}
int main(int argc,char** argv) {
  checkModel(); checkTouch(); checkSearch();
  Settings defaults;
  assert(defaults.valid()); defaults.idle=14; assert(!defaults.valid());
  assert(batteryPercent(4200)==100 && batteryPercent(3820)==50 && batteryPercent(3300)==0);
  assert(batteryPercent(0)<0 && batteryPercent(4600)<0);
  for (int i=3200;i<4310;i++) assert(batteryPercent(i)<=batteryPercent(i+1));
  Idle clockState{};clockState.touch(UINT32_MAX-200);
  assert(!clockState.tick(14798,15,false));assert(clockState.tick(14799,15,false));
  assert(!clockState.tick(16000,15,true));assert(!clockState.tick(90000,0,false));
  Motor speed;speed.speed=1;speed.setRPM(12);
  assert(speed.tick(2500,true)==72);speed.setRPM(24);
  assert(speed.tick(2500,true)==72 && speed.tick(3750,true)==0);
  uint16_t swatch[400];std::fill_n(swatch,400,0xf800);
  uint32_t red=albumTheme(swatch,20).accent;std::fill_n(swatch,400,0x001f);
  assert(red!=albumTheme(swatch,20).accent);
  assert(albumTheme(nullptr,0).accent!=red);
  Gesture pages;pages.page=2;pages.offset=2*Side;
  pages.input({355,206,true,0});pages.input({100,206,false,80});pages.tick(400);
  assert(pages.page==3 && pages.offset==3*Side);
  assert(pages.input({140,319,true,500})==Action::None);
  assert(pages.input({140,319,false,550})==Action::None);
  std::cout<<"PASS battery curve, invalid readings, idle rollover, speed, album palette, pairing page\n";
  std::vector<uint16_t> vinyl(Side*Side), square(FramePixels), cache(CacheBytes/2), thumb(Thumb*Thumb);
  Images images{vinyl.data(),cache.data(),thumb.data(),square.data()};
  drawVinyl(images.vinyl);
  assert(decode((uint8_t*)"nope",4,square.data(),images.thumb));
  if (argc>1) {
    // Optional directory of local responses for both providers (see README).
    for (bool apple : {true,false}) {
      auto stem=std::string(argv[1])+(apple?"/apple":"/deezer");
      JsonDocument doc;
      assert(!deserializeJson(doc,readFile(stem+".json")));
      Lookup q{1,"Daft Punk","Random Access Memories","Get Lucky"};
      assert(!selectCover(q,apple,doc).empty());
      auto jpeg=readFile(stem+".jpg");
      assert(!decode((const uint8_t*)jpeg.data(),int(jpeg.size()),square.data(),images.thumb));
      assert(std::count_if(square.begin(),square.end(),[&](uint16_t v) {return v!=square[0];})>1000);
      std::cout<<"PASS "<<stem<<" JSON + JPEG, "<<jpeg.size()<<" bytes\n";
    }
  }
  // Original geometric test art, unrelated to any provider response.
  sampleCover(square.data(),images.thumb,0);
  std::vector<CoverEntry> entries(2);
  CoverCache cacheTest;
  cacheTest.init(entries.data(),2);
  Lookup q1{1,"One","Album","Track"};
  Lookup q2{2,"Two","Album","Track"};
  Lookup q3{3,"Three","Album","Track"};
  cacheTest.remember(q1,square.data(),images.thumb);
  cacheTest.remember(q2,square.data(),images.thumb);
  strcpy(q1.title,"Track 2");
  std::vector<uint16_t> other(FramePixels),sm(Thumb*Thumb);
  assert(cacheTest.restore(q1,other.data(),sm.data()) && square==other && sm==thumb);
  cacheTest.remember(q3,square.data(),images.thumb);
  assert(!cacheTest.restore(q2,other.data(),sm.data()));
  assert(cacheTest.restore(q1,other.data(),sm.data()));
  std::cout<<"PASS decoded cover cache, album reuse and eviction\n";
  for (int i=0;i<StoredAngles;i++) {
    bakeFrame(images,square.data(),i);
    for (int quarter : {1,3}) {
      auto rot=orientedFrame(images,i+quarter*StoredAngles,other.data());
      for (int y=0;y<Label;y++) for (int x=0;x<Label;x++) {
        int dx=2*x-Label+1,dy=2*y-Label+1;
        int src=quarter==1 ? (Label-1-x)*Label+y : x*Label+Label-1-y;
        if (dx*dx+dy*dy>=(Label-1)*(Label-1)) src=y*Label+x;
        assert(rot[y*Label+x]==images.frame(i)[src]);
      }
    }
    auto* reversed=orientedFrame(images,i+2*StoredAngles,other.data());
    for (size_t j=0;j<FramePixels;++j)
      assert(reversed[j]==images.frame(i)[FramePixels-1-j]);
  }
  assert(images.frame(0)[90*Label+120]==square[90*Label+120]);
  assert(orientedFrame(images,36,other.data())[120*Label+(Label-1-90)]==square[90*Label+120]);
  lv_init();
  static lv_disp_draw_buf_t buf;
  static lv_disp_drv_t driver;
  lv_disp_draw_buf_init(&buf,dma1,dma2,Side*24);
  lv_disp_drv_init(&driver);
  driver.hor_res=driver.ver_res=Side;
  driver.draw_buf=&buf;
  driver.flush_cb=flush;
  driver.rounder_cb=[](lv_disp_drv_t*,lv_area_t* a) { a->x1&=~3; a->x2|=3; };
  lv_disp_drv_register(&driver);
  Gesture gesture;
  Player p;
  Screen ui;
  assert(ui.begin(images,0));
  auto render=[&](int i) {
    pixels=0;
    ui.render(p,gesture,i,100);
    lv_tick_inc(25);
    lv_refr_now(nullptr);
  };
  Desk desk{"192.0.2.40","10:28","Monday, Dec 14","AM","46°F   /   Partly cloudy",485291,82,4042,true};
  ui.deskUpdate(desk); render(0); save("pair");
  p.link=Link::Ready; p.playing=true;
  p.duration=234; p.elapsed=93;
  strcpy(p.title,"Late Summer"); strcpy(p.artist,"Solène Gray");
  ui.setPlayer(p); render(3); save("plain");
  ui.showArt(true); render(0); save("record");
  auto old=lcd[180*Side+141].full;
  render(36);
  assert(old!=lcd[180*Side+141].full);
  std::cout<<"LVGL rotation redrew "<<pixels<<" of "<<Side*Side<<" pixels\n";
  assert(pixels==FramePixels);
  render(108); assert(lcd[180*Side+141].full==orientedFrame(images,108,other.data())[(180-112)*Label+141-112]);
  gesture.offset=200; render(36); save("swipe");
  gesture.offset=Side; render(36); save("controls");
  gesture.offset=2*Side; render(36); save("customize");
  ui.choose(AlbumMode,0,0); render(0); save("studio");
  gesture.offset=0; render(0); save("vinyl");
  gesture.offset=Side; render(0); save("nowplaying");
  gesture.offset=Side*3; render(0); save("connect");
  ui.showClock(true,false);render(0); save("clock"); ui.showClock(false);
  gesture.offset=Side*2;
  ui.choose(3,1,0); ui.setVoice(Voice::Armed); render(36); save("custom-iris");
  gesture.offset=0; render(0); save("sleeve");
  ui.choose(1,2,0); render(0); save("focus");
  ui.setVoice(Voice::Listening); render(0); save("listening");
  ui.setVoice(Voice::Off);
  for (int t=0;t<6;t++) for (int home=0;home<3;home++) {
    assert(ui.choose(t,home,0)==t && ui.homeLayout()==home);
    gesture.offset=2*Side; render(24);
    gesture.offset=0; ui.showArt(false); render(24);
    ui.showArt(true); render(24); render(25);
    if (home) assert(pixels==0);
  }
  std::cout<<"PASS four pages, ten settings targets, all 18 theme/layout combinations and static home idle\n";
  ui.choose(0,0,0); gesture.offset=Side;
  ui.nextTheme(0);
  p.playing=false;
  ui.setPlayer(p); render(36); save("paused");
  ui.showArt(false); gesture.offset=0; render(0); save("theme");
  render(0); assert(pixels==0);
  std::cout<<"PASS all 144 rotations, LVGL partial refresh, controls and idle\n";
}
