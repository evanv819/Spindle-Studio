#include "touch.h"
#include "config.h"
#include "waveshare/Touch_SPD2010.h"
#include "waveshare/PWR_Key.h"

namespace spindle {
static QueueHandle_t contacts;
static void sample(void*) {
  Contact prev{};
  uint32_t lastPoint=0, lastPower=0, lastError=0;
  for (;;) {
    // INT wakes us immediately. Poll as well for boot handshake, missed
    // edges and controllers that keep the interrupt low during a slide.
    ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(prev.down ? 5 : 8));
    uint32_t now=millis();
    if (now-lastPower>=100) { PWR_Loop(); lastPower=now; }
    SPD2010_Touch touch{};
    esp_err_t err=tp_read_data(&touch);
    if (err!=ESP_OK && now-lastError>2000) {
      Serial.printf("[touch] I2C read error 0x%x\n",int(err)); lastError=now;
    }
    auto p=touch.rpt[0];
    Contact c=prev;
    if (err==ESP_OK && touch.touch_num && p.weight && p.x<Side && p.y<Side) {
      lastPoint=now;
      c={int16_t(p.x),int16_t(p.y),true,now};
    } else if (prev.down && ((touch.touch_num && !p.weight && err==ESP_OK) || now-lastPoint>=38)) {
      c.down=false; c.time=now;
    }
    if (c.down==prev.down && c.x==prev.x && c.y==prev.y) continue;
    // Never wait on rendering. Keep edge events, coalescing moves under load.
    if (c.down==prev.down && uxQueueSpacesAvailable(contacts)<4) continue;
    if (xQueueSend(contacts,&c,0)==pdTRUE) {
      prev=c;
#if SPINDLE_TRACE_TOUCH
      Serial.printf("[touch] %lu %s %d,%d\n",now,c.down?"down":"up",c.x,c.y);
#endif
    }
  }
}
bool startTouch() {
  contacts=xQueueCreate(32,sizeof(Contact));
  TaskHandle_t task=nullptr;
  if (!contacts || xTaskCreatePinnedToCore(sample,"touch",4096,nullptr,5,&task,0)!=pdPASS) return false;
  Touch_Set_Task(task);
  return true;
}
bool nextContact(Contact& c) { return xQueueReceive(contacts,&c,0)==pdTRUE; }
}
