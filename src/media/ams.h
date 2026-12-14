#pragma once
#include "../model.h"
namespace spindle {
bool startAms();
bool pollAms(Player&);
void sendAms(Action);
}
