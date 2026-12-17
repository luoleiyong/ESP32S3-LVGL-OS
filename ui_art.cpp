#include "ui_art.h"

#define ART_W 56
#define ART_H 56

LV_ATTRIBUTE_MEM_ALIGN static uint16_t s_artBuf[ART_W * ART_H];

/* 与 ui_icons.cpp 相同的图元思路，这里复制一份小工具，保持文件独立 */
static void artRect(lv_obj_t *cv, int x, int y, int w, int h, int r, lv_color_t c) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = c;
  d.bg_opa = LV_OPA_COVER;
  d.radius = r;
  lv_canvas_draw_rect(cv, x, y, w, h, &d);
}

static void artCircle(lv_obj_t *cv, int cx, int cy, int r, lv_color_t c) {
  artRect(cv, cx - r, cy - r, r * 2, r * 2, r, c);
}

static void artRing(lv_obj_t *cv, int cx, int cy, int r, int w, lv_color_t c) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_opa = LV_OPA_TRANSP;
  d.border_width = w;
  d.border_color = c;
  d.border_opa = LV_OPA_COVER;
  d.radius = r;
  lv_canvas_draw_rect(cv, cx - r, cy - r, r * 2, r * 2, &d);
}

static void artSeg(lv_obj_t *cv, int x1, int y1, int x2, int y2, int w, lv_color_t c) {
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = c;
  d.width = w;
  d.opa = LV_OPA_COVER;
  d.round_start = 1;
  d.round_end = 1;
  lv_point_t p[2] = {{(lv_coord_t)x1, (lv_coord_t)y1}, {(lv_coord_t)x2, (lv_coord_t)y2}};
  lv_canvas_draw_line(cv, p, 2, &d);
}

lv_obj_t *uiArtAstronautCreate(lv_obj_t *parent, lv_color_t bgColor) {
  /* 铺页面底色，画布四角与页面融合 */
  for (int i = 0; i < ART_W * ART_H; i++) s_artBuf[i] = bgColor.full;

  lv_obj_t *cv = lv_canvas_create(parent);
  lv_canvas_set_buffer(cv, s_artBuf, ART_W, ART_H, LV_IMG_CF_TRUE_COLOR);
  lv_obj_clear_flag(cv, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(cv, LV_OBJ_FLAG_SCROLLABLE);

  const lv_color_t space  = lv_color_hex(0xDFF3FB);  /* 浅蓝太空底 */
  const lv_color_t white = lv_color_hex(0xFFFFFF);
  const lv_color_t line  = lv_color_hex(0x94A3B8);   /* 宇航服描边 */
  const lv_color_t suit  = lv_color_hex(0xCBD5E1);   /* 四肢/背包 */
  const lv_color_t dark  = lv_color_hex(0x334155);   /* 面窗 */
  const lv_color_t hi    = lv_color_hex(0x93C5FD);   /* 面窗高光 */
  const lv_color_t red   = lv_color_hex(0xEF4444);
  const lv_color_t blue  = lv_color_hex(0x38BDF8);

  /* 圆形太空底 + 三颗星星 */
  artCircle(cv, 28, 28, 26, space);
  artCircle(cv, 13, 15, 1, white);
  artCircle(cv, 44, 19, 1, white);
  artCircle(cv, 16, 42, 1, white);

  /* 背包与四肢（在身体下层） */
  artRect(cv, 9, 30, 7, 15, 2, suit);          /* 背包 */
  artSeg(cv, 24, 44, 22, 51, 5, suit);         /* 左腿 */
  artSeg(cv, 32, 44, 34, 51, 5, suit);         /* 右腿 */
  artSeg(cv, 21, 33, 14, 41, 5, suit);         /* 左臂下垂 */
  artSeg(cv, 35, 33, 43, 27, 5, suit);         /* 右臂举起打招呼 */

  /* 身体：白色圆角矩形 + 灰色描边 */
  {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = white;
    d.bg_opa = LV_OPA_COVER;
    d.radius = 4;
    d.border_width = 1;
    d.border_color = line;
    d.border_opa = LV_OPA_COVER;
    lv_canvas_draw_rect(cv, 20, 31, 16, 15, &d);
  }

  /* 胸口面板 + 小红点 */
  artRect(cv, 24, 35, 8, 5, 1, blue);
  artCircle(cv, 30, 37, 1, red);

  /* 头盔：白色圆 + 灰描边 */
  artCircle(cv, 28, 22, 10, white);
  artRing(cv, 28, 22, 10, 1, line);

  /* 面窗 + 高光 */
  artRect(cv, 21, 18, 14, 9, 4, dark);
  artRect(cv, 23, 19, 5, 3, 1, hi);

  /* 天线 + 红尖 */
  artSeg(cv, 28, 12, 28, 8, 1, lv_color_hex(0x64748B));
  artCircle(cv, 28, 7, 2, red);

  return cv;
}
