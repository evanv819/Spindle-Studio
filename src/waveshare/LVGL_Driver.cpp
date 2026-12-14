// Spindle port of Waveshare LVGL_Arduino/LVGL_Driver.cpp. See docs/BASE.md.
#include "LVGL_Driver.h"
#include "Display_SPD2010.h"
#include <esp_heap_caps.h>
#include <esp_timer.h>

static lv_disp_draw_buf_t draw_buf;
static lv_disp_drv_t disp_drv;
static SemaphoreHandle_t dma;
static volatile uint32_t frames, rotations;
static bool rotationPending;
static volatile bool sentRotation;
void Lvgl_Mark_Rotation() { rotationPending=true; }
uint32_t Lvgl_Rotations() { return rotations; }
static volatile bool lastPart;
static volatile bool failed;
uint32_t Lvgl_Frames() { return frames; }

bool IRAM_ATTR Lvgl_Dma_Done(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void*) {
  BaseType_t woke = pdFALSE;
  if (lastPart && !failed) {
    frames=frames+1;
    if (sentRotation) rotations=rotations+1;
  }
  xSemaphoreGiveFromISR(dma, &woke);
  return woke == pdTRUE;
}

// LVGL 8 calls wait_cb before reusing a busy buffer. Only one color transfer
// can be outstanding. Leave the ISR independent of LVGL and the flash cache.
static void waitDma(lv_disp_drv_t* driver) {
  if (xSemaphoreTake(dma, pdMS_TO_TICKS(250)) == pdTRUE) {
    lv_disp_flush_ready(driver);
  } else {
    Serial.println("[LCD] DMA timeout, waiting for transfer completion");
  }
}

static void Lvgl_port_rounder_callback(lv_disp_drv_t*, lv_area_t* area) {
  area->x1 &= ~3;
  area->x2 |= 3;
}

static void Lvgl_Display_LCD(lv_disp_drv_t* driver, const lv_area_t* a, lv_color_t* pixels) {
  if (lastPart) failed = false;
  lastPart = lv_disp_flush_is_last(driver);
  if (lastPart) {
    sentRotation=rotationPending;
    rotationPending=false;
  }
  esp_err_t err = LCD_addWindow(a->x1,a->y1,a->x2,a->y2,&pixels->full);
  if (err != ESP_OK) {
    failed = true;
    Serial.printf("[LCD] draw_bitmap failed: %s\n", esp_err_to_name(err));
    lv_disp_flush_ready(driver);
  }
}

static void example_increase_lvgl_tick(void*) { lv_tick_inc(2); }

bool Lvgl_Init() {
  static_assert(sizeof(lv_color_t) == 2);
  constexpr size_t pixels = EXAMPLE_LCD_WIDTH * SPINDLE_LINES;
  constexpr int caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT;
  auto* buf1 = (lv_color_t*) heap_caps_malloc(pixels * 2, caps);
  auto* buf2 = (lv_color_t*) heap_caps_malloc(pixels * 2, caps);
  dma = xSemaphoreCreateBinary();
  if (!dma || !buf1 || !buf2) return false;
  lv_init();
  lv_disp_draw_buf_init(&draw_buf, buf1, buf2, pixels);
  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = EXAMPLE_LCD_WIDTH;
  disp_drv.ver_res = EXAMPLE_LCD_HEIGHT;
  disp_drv.flush_cb = Lvgl_Display_LCD;
  disp_drv.rounder_cb = Lvgl_port_rounder_callback;
  disp_drv.wait_cb = waitDma;
  disp_drv.full_refresh = 0;
  disp_drv.draw_buf = &draw_buf;
  if (!lv_disp_drv_register(&disp_drv)) return false;
  // Touch_Get_xy is read in touch.cpp. Timestamped input goes to the UI via
  // a queue instead of performing I2C inside lv_timer_handler.
  const esp_timer_create_args_t tick = {
    .callback = example_increase_lvgl_tick, .name = "lvgl_tick"
  };
  esp_timer_handle_t timer = nullptr;
  return esp_timer_create(&tick, &timer) == ESP_OK && esp_timer_start_periodic(timer, 2000) == ESP_OK;
}
