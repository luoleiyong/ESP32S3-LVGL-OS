#include "ui_common.h"
#include "esp_system.h"

/* 随机数（骰子）：64x64 画布画点数，点“摇一摇”快速滚动 10 帧后停住。
 * 点数颜色跟随主题强调色。 */

UiScreen uiDice = {NULL, NULL, NULL, NULL};

#define DICE_PX 64

LV_ATTRIBUTE_MEM_ALIGN static uint16_t s_diceBuf[DICE_PX * DICE_PX];

static lv_obj_t *s_cv = NULL;
static lv_timer_t *s_rollTimer = NULL;
static int s_face = 6;
static int s_frames = 0;

/* 六个面的点坐标（3x3 网格：16 / 32 / 48） */
static const int8_t kPips[6][6][2] = {
  {{32, 32}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}},
  {{18, 18}, {46, 46}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}},
  {{18, 18}, {32, 32}, {46, 46}, {-1, -1}, {-1, -1}, {-1, -1}},
  {{18, 18}, {46, 18}, {18, 46}, {46, 46}, {-1, -1}, {-1, -1}},
  {{18, 18}, {46, 18}, {32, 32}, {18, 46}, {46, 46}, {-1, -1}},
  {{18, 18}, {46, 18}, {18, 32}, {46, 32}, {18, 46}, {46, 46}},
};

static void diceDraw() {
  lv_color_t bg = lv_color_hex(COL_BG);
  for (int i = 0; i < DICE_PX * DICE_PX; i++) s_diceBuf[i] = bg.full;

  /* 骰子本体：白色圆角方块 + 深色描边 */
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = lv_color_hex(COL_SURFACE);
  d.bg_opa = LV_OPA_COVER;
  d.radius = 12;
  d.border_width = 2;
  d.border_color = lv_color_hex(COL_TEXT);
  d.border_opa = LV_OPA_COVER;
  lv_canvas_draw_rect(s_cv, 2, 2, 60, 60, &d);

  /* 点数：跟随主题强调色 */
  lv_color_t pip = lv_color_hex(uiAccentTextColor());
  d.border_width = 0;
  d.bg_color = pip;
  d.radius = 5;
  for (int i = 0; i < 6; i++) {
    int8_t px = kPips[s_face - 1][i][0];
    int8_t py = kPips[s_face - 1][i][1];
    if (px < 0) break;
    lv_canvas_draw_rect(s_cv, px - 5, py - 5, 10, 10, &d);
  }

  lv_obj_invalidate(s_cv);
}

static void rollTimerCb(lv_timer_t *t) {
  s_face = (int)(esp_random() % 6) + 1;
  diceDraw();

  if (--s_frames <= 0) {
    lv_timer_del(s_rollTimer);
    s_rollTimer = NULL;
  }
}

static void rollCb(lv_event_t *e) {
  LV_UNUSED(e);
  if (s_rollTimer) return;          /* 正在滚动 */
  s_frames = 10;
  s_rollTimer = lv_timer_create(rollTimerCb, 70, NULL);
}

void uiDiceCreate() {
  uiDice.scr = uiScreenCreate();
  uiDice.group = lv_group_create();
  lv_group_set_wrap(uiDice.group, true);

  uiTopBar(&uiDice, "随机数", &uiHome);
  lv_obj_t *content = uiContent(uiDice.scr, false);
  lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(content, UI_SP_M, 0);

  s_cv = lv_canvas_create(content);
  lv_canvas_set_buffer(s_cv, s_diceBuf, DICE_PX, DICE_PX, LV_IMG_CF_TRUE_COLOR);

  uiButton(content, uiDice.group, "摇一摇", 96, UI_BTN_H + 4, rollCb, NULL);

  diceDraw();
}
