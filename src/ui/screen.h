#pragma once
#include <lvgl.h>
#include "../studio.h"
#include "../media/images.h"

namespace spindle {
class Screen {
public:
  bool begin(Images images, int theme, int layout=0);
  int choose(int theme,int layout,uint32_t now);
  void setBattery(int percent);
  void deskUpdate(const Desk& d);
  void showClock(bool show,bool animate=true);
  void setSpeed(int rpm);
  int themeIndex() const {return palette;}
  uint32_t accent() const;
  bool clockVisible() const {return idle;}
  void setVoice(Voice state);
  int homeLayout() const {return layout;}
  void setPlayer(const Player& p);
  void showArt(bool ready);
  int nextTheme(uint32_t now);
  void render(const Player& p,const Gesture& g,int angle,uint32_t now);
private:
  lv_obj_t *battery;
  bool idle=false;
  int rpm=15;
  lv_obj_t *pairPage,*pairIP,*pairCode,*pairPower,*match,*matchLabel;
  lv_obj_t *clockPage,*timeText,*ampm,*dateText,*weatherText,*powerText,*btText,*ticks;
  void makeDesk(lv_obj_t* root);
  void paint();
  void selection();
  void customize(lv_obj_t* root);
  lv_obj_t *settings,*themeName,*swatch[5],*tile[3],*tileText[3];
  lv_obj_t *mic,*micText,*indicator,*bubble,*listening;
  lv_obj_t *vinyl,*spindle,*pin,*alternate,*sleeve,*noSleeve;
  lv_obj_t *altTitle,*altArtist,*counter,*altLabel,*artPlate;
  lv_img_dsc_t full{};
  Voice voice=Voice::Off;
  int layout=0;
  void buttons(int pressed);
  void status(const Player& p);
  Images images{};
  lv_obj_t *record,*details,*ring,*paper,*logo,*cover,*thumb,*fallback;
  lv_obj_t *title,*artist,*progress,*elapsed,*length,*hint,*toast,*toggle,*btn[3];
  lv_img_dsc_t disc{},art{},small{},print{},wash{};
  uint16_t *ink=nullptr,*reverse=nullptr,*gradient=nullptr;
  int palette=0,angle=-1,offset=0,pressed=-1,percent=-1,seconds=-1;
  bool ready=false;
  uint32_t toastAt=0;
};
}
