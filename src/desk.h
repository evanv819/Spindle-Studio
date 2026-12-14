#pragma once
#include "studio.h"
namespace spindle {
void initDesk(const Settings& s,bool online);
void studioNetwork();
bool readStudio(Settings& s);
void deskSample(Desk& d,const Settings& s,const Player& p,uint32_t accent,bool paused);
bool weatherRequest(char* url,size_t cap);
void weatherResult(float c,int code);
void publishCover(const uint16_t* pixels);
}
