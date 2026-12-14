#pragma once
#include "images.h"
namespace spindle {
bool wifiConfigured();
bool startArt(Images images);
void requestArt(const Player& p);
bool artReady();
int availableAngle(int requested);
}
