#include "ui_canvas_mem.h"
#include <lvgl.h>

#define GAME_W 112
#define GAME_H 88

LV_ATTRIBUTE_MEM_ALIGN static uint16_t s_gameBuf[GAME_W * GAME_H];

uint16_t *uiGameCanvasBuf() {
  return s_gameBuf;
}
