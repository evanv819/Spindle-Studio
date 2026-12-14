#include "screen.h"
#include <cstdio>
extern "C" {
LV_FONT_DECLARE(spindle_92)
LV_FONT_DECLARE(spindle_26)
LV_FONT_DECLARE(spindle_18)
}

namespace spindle {
namespace {
Theme themes[]={
  {"Evergreen",0x1ed760,0x117c44,0x5cf396,0x1a3126},
  {"Apricot",0xffad72,0x984c2b,0xffdb9b,0x392922},
  {"Sea glass",0x78e0ca,0x166b69,0xc6f8df,0x183032},
  {"Iris",0xbbafff,0x584099,0xead3ff,0x2b253f},
  {"Rose",0xff8fa7,0x913451,0xffccd0,0x3c2533},
  {"Album",0x1ed760,0x117c44,0x5cf396,0x1a3126}
};
constexpr int ThemeCount=sizeof(themes)/sizeof(themes[0]);
constexpr uint32_t Dark=0x090d0b, White=0xffffff, Muted=0xc7d4ce;
constexpr int PrintSize=116;
constexpr int Origin=(Side-Label)/2;
static_assert(Origin%4==0 && Label%4==0,"panel-aligned label");
constexpr int BarWidth=298;
constexpr int WashHeight=260;
// A small ordered dither softens RGB565 banding. Generate it only when a
// palette changes so a swipe can use a plain, opaque bitmap copy.
void shade(uint16_t* pixels,uint32_t top) {
  constexpr int pattern[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
  for (int y=0;y<WashHeight;y++) {
    float t=1.f-y/float(WashHeight-1);
    float strength=t*t*(2.f-t);
    int r=8+int(((top>>16)-8)*strength);
    int g=12+int((((top>>8)&255)-12)*strength);
    int b=8+int(((top&255)-8)*strength);
    for (int x=0;x<Side;x++) {
      int noise=pattern[y&3][x&3];
      *pixels++=uint16_t((((r+noise/2)>>3)<<11) | (((g+noise/4)>>2)<<5) | ((b+noise/2)>>3));
    }
  }
}

void fill(lv_obj_t* o,uint32_t hex) {
  lv_obj_set_style_bg_color(o,lv_color_hex(hex),0);
  lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
}
void fade(lv_obj_t* o,uint32_t top,uint32_t bottom,int stop=255) {
  fill(o,top);
  lv_obj_set_style_bg_grad_color(o,lv_color_hex(bottom),0);
  lv_obj_set_style_bg_grad_dir(o,LV_GRAD_DIR_VER,0);
  lv_obj_set_style_bg_grad_stop(o,stop,0);
}
lv_obj_t* box(lv_obj_t* parent,int x,int y,int w,int h,uint32_t color,int radius=0) {
  auto o=lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(o,w,h);
  lv_obj_set_pos(o,x,y);
  if (radius) lv_obj_set_style_radius(o,radius,0);
  fill(o,color);
  return o;
}
lv_obj_t* label(lv_obj_t* parent,const char* text,const lv_font_t* font,uint32_t color,int y,int w=0) {
  auto o=lv_label_create(parent);
  lv_obj_set_style_text_color(o,lv_color_hex(color),0);
  lv_obj_set_style_text_font(o,font,0);
  lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);
  if (w) {
    lv_obj_set_width(o,w);
    lv_label_set_long_mode(o,LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_anim_speed(o,36,0);
  }
  lv_label_set_text(o,text);
  lv_obj_align(o,LV_ALIGN_TOP_MID,0,y);
  return o;
}
void visible(lv_obj_t* obj,bool show) {
  if (show) lv_obj_clear_flag(obj,LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(obj,LV_OBJ_FLAG_HIDDEN);
}
void descriptor(lv_img_dsc_t& d,int side,const uint16_t* p) {
  d.header.cf=LV_IMG_CF_TRUE_COLOR;
  d.header.w=side; d.header.h=side;
  d.data_size=side*side*2;
  d.data=reinterpret_cast<const uint8_t*>(p);
}
lv_obj_t* image(lv_obj_t* parent,lv_img_dsc_t& d,int y) {
  auto o=lv_img_create(parent);
  lv_img_set_src(o,&d);
  lv_obj_set_pos(o,(Side-d.header.w)/2,y);
  return o;
}
void dots(lv_obj_t* page,int active) {
  for (int i=0;i<4;i++) box(page,181+13*i+(i>active?6:0),374,i==active?12:6,6,i==active?White:0x58645f,3);
}
void clockText(lv_obj_t* o,int n) { lv_label_set_text_fmt(o,"%d:%02d",n/60,n%60); }
void text(lv_obj_t* o,const char* value) {
  if (strcmp(lv_label_get_text(o),value)) lv_label_set_text(o,value);
}
}

bool Screen::begin(Images img,int theme,int home) {
  images=img;
  layout=std::clamp(home,0,2);
  palette=theme>=0 && theme<ThemeCount ? theme : 0;
  ink=(uint16_t*)lv_mem_alloc(PrintSize*PrintSize*2);
  reverse=(uint16_t*)lv_mem_alloc(FramePixels*2);
  if (!ink || !reverse) return false;
  if (palette) drawVinyl(images.vinyl,themes[palette].accent,true);
  auto root=lv_scr_act();
  lv_obj_clear_flag(root,LV_OBJ_FLAG_SCROLLABLE);
  fill(root,Dark);
  record=box(root,0,0,Side,Side,Dark);
  descriptor(disc,Side,img.vinyl);
  vinyl=image(record,disc,0);
  ring=lv_arc_create(record);
  lv_obj_remove_style_all(ring);
  lv_obj_clear_flag(ring,LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(ring,404,404);
  lv_obj_center(ring);
  lv_arc_set_rotation(ring,270);
  lv_arc_set_bg_angles(ring,0,360);
  lv_arc_set_angles(ring,0,0);
  lv_obj_set_style_arc_color(ring,lv_color_hex(0x343641),LV_PART_MAIN);
  lv_obj_set_style_arc_width(ring,4,LV_PART_MAIN);
  lv_obj_set_style_arc_width(ring,4,LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(ring,true,LV_PART_INDICATOR);

  paper=box(record,Origin,Origin,Label,Label,White,LV_RADIUS_CIRCLE);
  descriptor(print,PrintSize,ink);
  logo=image(record,print,(Side-PrintSize)/2);
  lv_img_set_antialias(logo,false);
  // Until artwork arrives, these objects stay hidden and point to safe storage.
  descriptor(art,Label,img.vinyl);
  cover=image(record,art,Origin);
  visible(cover,false);
  spindle=box(record,198,198,16,16,0xc1bbc0,LV_RADIUS_CIRCLE);
  pin=box(record,200,200,12,12,0x06070b,LV_RADIUS_CIRCLE);
  alternate=box(record,12,12,388,388,Dark,LV_RADIUS_CIRCLE);
  artPlate=box(alternate,96,35,196,196,Dark,10);
  noSleeve=label(artPlate,LV_SYMBOL_AUDIO,&lv_font_montserrat_48,White,0);
  lv_obj_center(noSleeve);
  descriptor(full,Label,img.vinyl);
  sleeve=image(alternate,full,39);
  lv_obj_set_x(sleeve,100);
  counter=label(alternate,"0:00",&lv_font_montserrat_48,White,111);
  altLabel=label(alternate,"PLAYING",&lv_font_montserrat_16,White,73);
  altTitle=label(alternate,"",&spindle_26,White,246,310);
  altArtist=label(alternate,"",&spindle_18,Muted,284,272);
  hint=label(record,"",&lv_font_montserrat_16,White,314);
  battery=label(record,"",&lv_font_montserrat_16,White,354);
  toast=label(record,"",&lv_font_montserrat_18,White,27);
  visible(toast,false);

  details=box(root,Side,0,Side,Side,Dark);
  gradient=(uint16_t*)lv_mem_alloc(Side*WashHeight*2);
  if (gradient) {
    descriptor(wash,Side,gradient);
    wash.header.h=WashHeight;
    wash.data_size=Side*WashHeight*2;
    image(details,wash,0);
  }
  fallback=box(details,(Side-Thumb)/2,21,Thumb,Thumb,White,12);
  auto note=label(fallback,LV_SYMBOL_AUDIO,&lv_font_montserrat_32,Dark,0);
  lv_obj_center(note);
  descriptor(small,Thumb,img.vinyl);
  thumb=image(details,small,21);
  visible(thumb,false);
  title=label(details,"",&spindle_26,White,149,352);
  artist=label(details,"",&spindle_18,Muted,184,342);
  box(details,57,222,BarWidth,5,0x43544b,3);
  progress=box(details,57,222,1,5,White,3);
  elapsed=label(details,"0:00",&lv_font_montserrat_16,Muted,0);
  lv_obj_align(elapsed,LV_ALIGN_TOP_LEFT,57,234);
  length=label(details,"--:--",&lv_font_montserrat_16,Muted,0);
  lv_obj_align(length,LV_ALIGN_TOP_RIGHT,-57,234);
  const char* icons[]={LV_SYMBOL_PREV,LV_SYMBOL_PLAY,LV_SYMBOL_NEXT};
  for (int i=0;i<3;i++) {
    int r=Radius[i];
    btn[i]=box(details,ControlX[i]-r,ControlY-r,2*r,2*r,Dark,LV_RADIUS_CIRCLE);
    auto icon=label(btn[i],icons[i],i==1?&lv_font_montserrat_32:&lv_font_montserrat_26,
                    i==1?Dark:White,0);
    lv_obj_center(icon);
    if (i==1) toggle=icon;
  }
  dots(details,1);
  makeDesk(root);
  customize(root);
  paint();
  selection();
  setVoice(Voice::Off);
  setPlayer(Player{});
  return true;
}

void Screen::customize(lv_obj_t* root) {
  settings=box(root,Side*2,0,Side,Side,Dark);
  if (gradient) image(settings,wash,0);
  label(settings,"Customize",&lv_font_montserrat_26,White,21);
  themeName=label(settings,"",&lv_font_montserrat_16,White,57);
  for (int i=0;i<5;++i) {
    swatch[i]=box(settings,colorX(i)-30,ColorY-30,60,60,Dark,30);
    auto dot=box(swatch[i],5,5,50,50,Dark,25);
    fade(dot,themes[i].glow,themes[i].accent,180);
  }
  const char* names[]={"Vinyl","Sleeve","Focus"};
  for (int i=0;i<3;++i) {
    auto t=tile[i]=box(settings,layoutX(i)-50,LayoutY-45,100,90,Dark,18);
    tileText[i]=label(t,names[i],&lv_font_montserrat_16,White,59);
    if (i==0) {
      box(t,29,10,42,42,0x030605,21);
      box(t,40,21,20,20,White,10);
      box(t,47,28,6,6,Dark,3);
    } else if (i==1) {
      auto card=box(t,31,11,38,38,White,5);
      lv_obj_center(label(card,LV_SYMBOL_AUDIO,&lv_font_montserrat_18,Dark,0));
    } else {
      auto clock=box(t,17,15,66,32,Dark,10);
      lv_obj_center(label(clock,"2:45",&lv_font_montserrat_18,White,0));
    }
  }
  match=box(settings,66,VoiceY-32,142,64,Dark,32);
  matchLabel=label(match,"Album color",&lv_font_montserrat_16,White,0);
  lv_obj_center(matchLabel);
  mic=box(settings,222,VoiceY-32,124,64,Dark,32);
  micText=label(mic,"",&lv_font_montserrat_16,White,0);
  lv_obj_align(micText,LV_ALIGN_LEFT_MID,12,0);
  indicator=box(mic,68,18,48,28,0x65746d,14);
  box(indicator,4,4,20,20,White,10);
  dots(settings,2);
  lv_obj_move_foreground(clockPage);
  bubble=box(root,106,177,200,58,White,29);
  listening=label(bubble,"Listening...",&lv_font_montserrat_18,Dark,0);
  lv_obj_center(listening);
}

void Screen::makeDesk(lv_obj_t* root) {
  pairPage=box(root,Side*3,0,Side,Side,Dark);
  if(gradient) image(pairPage,wash,0);
  label(pairPage,LV_SYMBOL_WIFI,&lv_font_montserrat_26,White,35);
  label(pairPage,"Spindle Studio",&lv_font_montserrat_26,White,79);
  label(pairPage,"Open on the same Wi-Fi",&lv_font_montserrat_16,Muted,122);
  label(pairPage,"spindle.local",&lv_font_montserrat_22,White,151);
  pairIP=label(pairPage,"Joining Wi-Fi...",&lv_font_montserrat_16,Muted,183);
  box(pairPage,128,219,156,1,0x384640);
  label(pairPage,"Pairing code",&lv_font_montserrat_16,Muted,238);
  pairCode=label(pairPage,"------",&lv_font_montserrat_32,White,263);
  lv_obj_set_style_text_letter_space(pairCode,4,0);
  pairPower=label(pairPage,"",&lv_font_montserrat_16,White,325);
  dots(pairPage,3);
  clockPage=box(root,0,0,Side,Side,Dark);
  if(gradient) image(clockPage,wash,0);
  ticks=lv_obj_create(clockPage);
  lv_obj_remove_style_all(ticks);lv_obj_set_size(ticks,Side,Side);
  lv_obj_add_event_cb(ticks,[](lv_event_t* e){
    auto* screen=static_cast<Screen*>(lv_event_get_user_data(e));
    auto* ctx=lv_event_get_draw_ctx(e);
    lv_draw_line_dsc_t line;lv_draw_line_dsc_init(&line);
    line.round_start=line.round_end=true;
    for(int i=0;i<60;i++) {
      float a=i*(6.2831853f/60.f);
      auto at=[&](int radius)->lv_point_t {return {lv_coord_t(206+lroundf(sinf(a)*radius)),lv_coord_t(206-lroundf(cosf(a)*radius))};};
      line.width=i%5?2:3;line.opa=i%5?95:255;
      line.color=lv_color_hex(i%5?0xb8c2c0:screen->accent());
      auto p=at(i%5?191:182),q=at(195);lv_draw_line(ctx,&line,&p,&q);
    }
  },LV_EVENT_DRAW_MAIN,this);
  dateText=label(clockPage,"",&lv_font_montserrat_22,White,75);
  timeText=label(clockPage,"--:--",&spindle_92,White,111);
  lv_obj_set_style_text_letter_space(timeText,-4,0);
  ampm=label(clockPage,"",&lv_font_montserrat_18,White,219);
  weatherText=label(clockPage,"",&spindle_18,White,267,300);
  btText=label(clockPage,"",&lv_font_montserrat_16,Muted,0);
  lv_obj_align(btText,LV_ALIGN_TOP_MID,-58,316);
  powerText=label(clockPage,"",&lv_font_montserrat_16,White,0);
  lv_obj_align(powerText,LV_ALIGN_TOP_MID,60,316);
  box(clockPage,205,317,1,16,0x586360);
  visible(clockPage,false);
}
void Screen::deskUpdate(const Desk& d) {
  char code[24]="------";
  if(d.code && *d.ip) snprintf(code,sizeof(code),"%06lu",(unsigned long)d.code);
  text(pairCode,code);
  text(pairIP,*d.ip ? d.ip : "Wi-Fi offline");
  text(dateText,*d.date ? d.date : "Waiting for time");
  text(timeText,*d.time ? d.time : "--:--");
  text(ampm,d.period);
  text(weatherText,*d.weather ? d.weather : "Tap to wake");
  text(btText,d.bluetooth ? LV_SYMBOL_BLUETOOTH "  Linked" : LV_SYMBOL_BLUETOOTH "  Offline");
  setBattery(d.battery);
  char volts[48];
  if(d.battery>=0) snprintf(volts,sizeof(volts),"%s   /   %.2f V",lv_label_get_text(battery),d.mv/1000.);
  else strcpy(volts,"Battery unavailable");
  text(pairPower,volts);
  text(powerText,d.battery>=0 ? lv_label_get_text(battery) : LV_SYMBOL_BATTERY_EMPTY "  --");
}
void Screen::showClock(bool show,bool animate) {
  if (idle==show) return;
  idle=show;
  visible(clockPage,show);
  if(show && animate) lv_obj_fade_in(clockPage,250,0);
  if(!show) angle=-1;
}

void Screen::setVoice(Voice state) {
  voice=state;
  bool on=state==Voice::Armed || state==Voice::Listening;
  text(micText,state==Voice::Failed ? "Retry" : state==Voice::Starting ?
       "Wait" : "Voice");
  fill(indicator,on ? themes[palette].accent : 0x65746d);
  lv_obj_set_x(lv_obj_get_child(indicator,0),on?24:4);
  fill(bubble,themes[palette].glow);
  visible(bubble,state==Voice::Listening);
}

void Screen::selection() {
  auto t=themes[palette];
  text(themeName,t.name);
  for (int i=0;i<5;++i) fill(swatch[i],i==palette?White:Dark);
  for (int i=0;i<3;++i) {
    fade(tile[i],i==layout?t.glow:t.base,i==layout?t.accent:0x19211f);
    lv_obj_set_style_text_color(tileText[i],lv_color_hex(i==layout?Dark:White),0);
  }
  fade(mic,t.base,0x161d19);
  fade(match,palette==AlbumMode?t.glow:t.base,palette==AlbumMode?t.accent:0x161d19);
  lv_obj_set_style_text_color(matchLabel,lv_color_hex(palette==AlbumMode?Dark:White),0);
  lv_obj_set_style_text_color(pairCode,lv_color_hex(t.glow),0);
  lv_obj_set_style_text_color(ampm,lv_color_hex(t.glow),0);
  lv_obj_invalidate(ticks);
  fade(alternate,t.top,Dark,177);
  fade(artPlate,t.glow,t.accent);
  lv_obj_set_style_text_color(altLabel,lv_color_hex(t.glow),0);
  visible(vinyl,!layout); visible(spindle,!layout); visible(pin,!layout);
  visible(alternate,layout!=0);
  visible(counter,layout==2); visible(altLabel,layout==2);
  visible(artPlate,layout==1);
  lv_obj_set_y(altTitle,layout==1 ? 246 : 200);
  lv_obj_set_y(altArtist,layout==1 ? 284 : 242);
  lv_obj_set_y(hint,layout ? 320 : 318);
  visible(sleeve,ready && layout==1);
  visible(paper,!ready && !layout); visible(logo,!ready && !layout);
  visible(cover,ready && !layout);
  angle=seconds=-1;
  setVoice(voice);
}

void Screen::setBattery(int pct) {
  char b[36]{};
  if (pct>=0) snprintf(b,sizeof(b),"%s  %d%%",pct>=90?LV_SYMBOL_BATTERY_FULL:pct>=65?LV_SYMBOL_BATTERY_3:pct>=40?LV_SYMBOL_BATTERY_2:pct>=15?LV_SYMBOL_BATTERY_1:LV_SYMBOL_BATTERY_EMPTY,pct);
  if(!strcmp(b,lv_label_get_text(battery)))return;
  text(battery,b);
  if (pct>=0) lv_obj_set_style_text_color(battery,lv_color_hex(pct<15?0xff957a:0xe6eae8),0);
}
void Screen::buttons(int down) {
  pressed=down;
  for (int i=0;i<3;i++) {
    auto t=themes[palette];
    if (down==i) fade(btn[i],White,i==1?t.glow:t.base);
    else if (i==1) fade(btn[i],t.glow,t.accent,202);
    else fade(btn[i],t.base,0x151917);
  }
}

void Screen::paint() {
  auto t=themes[palette];
  auto c=t.accent;
  if (gradient) { shade(gradient,t.top); lv_obj_invalidate(details); lv_obj_invalidate(settings); lv_obj_invalidate(pairPage); lv_obj_invalidate(clockPage); }
  else { fade(details,t.top,Dark,165); fade(settings,t.top,Dark,165); }
  lv_obj_set_style_arc_color(ring,lv_color_mix(lv_color_hex(c),lv_color_hex(0x161917),54),LV_PART_MAIN);
  lv_obj_set_style_arc_color(ring,lv_color_hex(c),LV_PART_INDICATOR);
  fade(progress,t.glow,c);
  fill(paper,c);
  fade(fallback,t.glow,c);
  buttons(pressed);
  // Render the plain paper artwork once per theme. LVGL only needs to
  // rotate this small opaque print while waiting for a cover.
  auto plate=box(lv_scr_act(),0,0,PrintSize,PrintSize,c);
  auto word=label(plate,"Spindle",&lv_font_montserrat_26,Dark,10);
  lv_obj_set_style_text_letter_space(word,-1,0);
  char speed[24];
  snprintf(speed,sizeof(speed),"%d RPM",rpm);
  label(plate,speed,&lv_font_montserrat_16,Dark,84);
  for (int x : {9,78}) {
    box(plate,x,55,29,2,Dark);
    box(plate,x,60,29,2,Dark);
  }
  lv_obj_update_layout(plate);
  lv_snapshot_take_to_buf(plate,LV_IMG_CF_TRUE_COLOR,&print,ink,PrintSize*PrintSize*2);
  lv_obj_del(plate);
  lv_img_set_src(logo,&print);
  lv_obj_invalidate(logo);
}

int Screen::nextTheme(uint32_t now) {
  return choose((palette+1)%ThemeCount,-1,now);
}
int Screen::choose(int theme,int home,uint32_t now) {
  if (home>=0 && home<3) layout=home;
  if (theme>=0 && theme<ThemeCount && palette!=theme) {
    palette=theme;
    drawVinyl(images.vinyl,themes[palette].accent,true);
    lv_obj_invalidate(record);
    paint();
  }
  selection();
  toastAt=now;
  lv_obj_set_style_text_color(toast,lv_color_hex(themes[palette].accent),0);
  text(toast,themes[palette].name);
  visible(toast,offset==0);
  return palette;
}
void Screen::status(const Player& p) {
  const char* message="";
  const char* sub="Start music on iPhone";
  switch (p.link) {
    case Link::Waiting: message=LV_SYMBOL_BLUETOOTH "  Pair Spindle"; sub="Open Bluetooth on iPhone"; break;
    case Link::Pairing: message="Pairing..."; sub="Check your iPhone"; break;
    case Link::Discovering: message="Connecting..."; sub="Waiting for Apple Media Service"; break;
    default: if (!*p.title) message="Play music on iPhone"; break;
  }
  text(hint,message);
  text(altTitle,*p.title ? p.title : "Spindle");
  text(altArtist,*p.artist ? p.artist : *p.title ? p.album : "");
  text(altLabel,p.playing ? "NOW PLAYING" : "PAUSED");
  text(title,*p.title ? p.title : "Spindle");
  text(artist,*p.artist ? p.artist : *p.title ? p.album : sub);
}
void Screen::setPlayer(const Player& p) {
  status(p);
  text(toggle,p.playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
  lv_obj_align(toggle,LV_ALIGN_CENTER,p.playing?0:3,0);
  if (p.duration>0) clockText(length,int(p.duration));
  else text(length,"--:--");
  seconds=percent=-1;
}
uint32_t Screen::accent() const { return themes[palette].accent; }
void Screen::setSpeed(int value) { if (rpm!=value) {rpm=value;paint();} }
void Screen::showArt(bool on) {
  if (ready==on) return;
  ready=on;
  if (on && images.thumb) {
    themes[AlbumMode]=albumTheme(images.thumb,Thumb);
    if (palette==AlbumMode) {
      drawVinyl(images.vinyl,accent(),true);
      paint(); selection(); lv_obj_invalidate(record);
    }
  }
  angle=-1;
  art.data=reinterpret_cast<const uint8_t*>(on ? images.frames : images.vinyl);
  small.data=reinterpret_cast<const uint8_t*>(on ? images.thumb : images.vinyl);
  full.data=reinterpret_cast<const uint8_t*>(on ? images.still : images.vinyl);
  visible(sleeve,on && layout==1);
  lv_obj_invalidate(sleeve);
  visible(paper,!on && !layout); visible(logo,!on && !layout); visible(fallback,!on);
  visible(cover,on && !layout); visible(thumb,on);
  lv_obj_invalidate(cover); lv_obj_invalidate(thumb);
#ifdef ARDUINO
  // One short label reveal on an album change. Do not layer full-screen
  // motion over a swipe or redraw the entire platter while playing.
  if(on && !idle && offset==0 && !layout) lv_obj_fade_in(cover,160,0);
#endif
}

void Screen::render(const Player& p,const Gesture& g,int frame,uint32_t now) {
  if (g.offset!=offset) {
    offset=g.offset;
    lv_obj_set_x(record,-offset);
    lv_obj_set_x(details,Side-offset);
    lv_obj_set_x(settings,2*Side-offset);
    lv_obj_set_x(pairPage,3*Side-offset);
  }
  int down=g.page==1 ? g.pressed : -1;
  if (down!=pressed) buttons(down);
  if (!lv_obj_has_flag(toast,LV_OBJ_FLAG_HIDDEN) && now-toastAt>1100) visible(toast,false);
  if (!idle && !layout && offset<Side && frame!=angle) {
    angle=frame;
    if (ready) {
      art.data=reinterpret_cast<const uint8_t*>(orientedFrame(images,frame,reverse));
      // LVGL 8.3 adds five pixels to each side of object invalidations.
      // This opaque, fixed-size image needs only its aligned bounds. Keep
      // normal object invalidation while either page is moving.
      if (offset==0) {
        constexpr lv_area_t labelArea{Origin,Origin,Origin+Label-1,Origin+Label-1};
        _lv_inv_area(lv_obj_get_disp(cover),&labelArea);
      } else lv_obj_invalidate(cover);
    } else {
      lv_img_set_angle(logo,frame*(3600/Angles));
    }
  }
  float pos=p.position(now);
  int degree=p.duration>0 ? int(pos*360/p.duration) : 0;
  if (degree!=percent) {
    percent=degree;
    lv_arc_set_end_angle(ring,degree);
    visible(progress,degree!=0);
    lv_obj_set_width(progress,std::max(1,degree*BarWidth/360));
  }
  if (int(pos)!=seconds) { seconds=int(pos); clockText(elapsed,seconds); if (layout==2) clockText(counter,seconds); }
}
}
