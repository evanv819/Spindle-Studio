#pragma once
#include <lvgl.h>
#include <esp_lcd_panel_io.h>

bool Lvgl_Init();
bool Lvgl_Dma_Done(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void*);
uint32_t Lvgl_Frames();
void Lvgl_Mark_Rotation();
uint32_t Lvgl_Rotations();
