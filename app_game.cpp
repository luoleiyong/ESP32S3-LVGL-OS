#include "ui_common.h"
#include "ui_canvas_mem.h"
#include "input.h"
#include "esp_system.h"

/* 贪吃蛇：14x11 格、每格 8px，画布 112x88。
 * 摇杆方向通过导航回调直接改蛇头方向（不产生焦点移动），
 * 点击画布暂停/继续，结束后点击重来。 */

UiScreen uiGame = {NULL, NULL, NULL, NULL};

#define GW    14
#define GH    11
#define CELL  8
#define GAME_TICK_MS 170

/* 画布缓冲与另两个游戏共用（见 ui_canvas_mem.h），进入本页时整屏重绘 */
static uint16_t *s_buf = NULL;

static lv_obj_t *s_cv = NULL;
static lv_obj_t *s_scoreLbl = NULL;
static lv_obj_t *s_hint = NULL;
static lv_timer_t *s_timer = NULL;

static int8_t s_body[GW * GH][2];
static int s_len = 0;
static int8_t s_dirX = 1, s_dirY = 0;
static int8_t s_pendX = 1, s_pendY = 0;
static int8_t s_foodX = 7, s_foodY = 5;
static int s_score = 0;
static int s_best = 0;
static bool s_over = false;
static bool s_pause = false;

static void gameDraw();

static void placeFood() {
  /* 随机选一个空格；极端情况下退化为顺序扫描 */
  for (int tries = 0; tries < 40; tries++) {
    int x = (int)(esp_random() % GW);
    int y = (int)(esp_random() % GH);
    bool onBody = false;
    for (int i = 0; i < s_len; i++) {
      if (s_body[i][0] == x && s_body[i][1] == y) { onBody = true; break; }
    }
    if (!onBody) { s_foodX = (int8_t)x; s_foodY = (int8_t)y; return; }
  }
  for (int y = 0; y < GH; y++) {
    for (int x = 0; x < GW; x++) {
      bool onBody = false;
      for (int i = 0; i < s_len; i++) {
        if (s_body[i][0] == x && s_body[i][1] == y) { onBody = true; break; }
      }
      if (!onBody) { s_foodX = (int8_t)x; s_foodY = (int8_t)y; return; }
    }
  }
}

static void gameReset() {
  s_len = 3;
  s_body[0][0] = 7; s_body[0][1] = 5;
  s_body[1][0] = 6; s_body[1][1] = 5;
  s_body[2][0] = 5; s_body[2][1] = 5;
  s_dirX = 1; s_dirY = 0;
  s_pendX = 1; s_pendY = 0;
  s_score = 0;
  s_over = false;
  s_pause = false;
  placeFood();
  gameDraw();

  char buf[32];
  snprintf(buf, sizeof(buf), "得分 0 · 最高 %d", s_best);
  lv_label_set_text(s_scoreLbl, buf);
  lv_label_set_text(s_hint, "暂停·长按退出");
}

static void gameOver() {
  s_over = true;
  if (s_score > s_best) s_best = s_score;
  lv_label_set_text(s_hint, "游戏结束，点击重来");
  gameDraw();
}

static void gameStep() {
  if (s_over || s_pause) return;

  /* 禁止 180 度掉头 */
  if (!(s_pendX == -s_dirX && s_pendY == -s_dirY)) {
    s_dirX = s_pendX;
    s_dirY = s_pendY;
  }

  int nx = s_body[0][0] + s_dirX;
  int ny = s_body[0][1] + s_dirY;

  if (nx < 0 || ny < 0 || nx >= GW || ny >= GH) { gameOver(); return; }
  for (int i = 0; i < s_len - 1; i++) {
    if (s_body[i][0] == nx && s_body[i][1] == ny) { gameOver(); return; }
  }

  bool ate = (nx == s_foodX && ny == s_foodY);

  if (ate) {
    if (s_len < GW * GH) s_len++;
    s_score++;
    placeFood();
  }

  for (int i = s_len - 1; i > 0; i--) {
    s_body[i][0] = s_body[i - 1][0];
    s_body[i][1] = s_body[i - 1][1];
  }
  s_body[0][0] = (int8_t)nx;
  s_body[0][1] = (int8_t)ny;

  char buf[32];
  snprintf(buf, sizeof(buf), "得分 %d · 最高 %d", s_score, s_best);
  lv_label_set_text(s_scoreLbl, buf);

  gameDraw();
}

static void gameDraw() {
  lv_color_t bg = lv_color_hex(COL_BG);
  for (int i = 0; i < GW * CELL * GH * CELL; i++) s_buf[i] = bg.full;

  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_opa = LV_OPA_COVER;
  d.radius = 2;

  /* 食物：红色圆点 */
  d.bg_color = lv_color_hex(0xE11D48);
  d.radius = 3;
  lv_canvas_draw_rect(s_cv, s_foodX * CELL + 1, s_foodY * CELL + 1, 6, 6, &d);

  /* 蛇身：强调色圆角块；蛇头用深一档的文字色区分 */
  lv_color_t bodyC = lv_color_hex(uiAccentColor());
  lv_color_t headC = lv_color_hex(uiAccentTextColor());
  d.radius = 2;
  for (int i = s_len - 1; i >= 0; i--) {
    d.bg_color = (i == 0) ? headC : bodyC;
    lv_canvas_draw_rect(s_cv, s_body[i][0] * CELL, s_body[i][1] * CELL, 7, 7, &d);
  }

  lv_obj_invalidate(s_cv);
}

static void gameTimerCb(lv_timer_t *t) {
  LV_UNUSED(t);
  if (lv_scr_act() != uiGame.scr) return;
  gameStep();
}

static void gameNav(int8_t dx, int8_t dy) {
  if (s_over) return;
  if (dx) { s_pendX = dx; s_pendY = 0; }
  else if (dy) { s_pendX = 0; s_pendY = dy; }
  s_pause = false;
}

static void gameClickCb(lv_event_t *e) {
  LV_UNUSED(e);
  if (s_over) {
    gameReset();
  } else {
    s_pause = !s_pause;
    lv_label_set_text(s_hint, s_pause ? "已暂停 点击继续" : "暂停·长按退出");
  }
}

/* 方向导航模式下摇杆不再移动焦点，顶栏返回键够不着，
 * 用长按画布退出到主页 */
static void gameLongPressCb(lv_event_t *e) {
  LV_UNUSED(e);
  uiGoHome();
}

static void uiGameShow() {
  inputSetNavigationHandler(gameNav);
  gameReset();
}

void uiGameCreate() {
  uiGame.scr = uiScreenCreate();
  uiGame.group = lv_group_create();
  lv_group_set_wrap(uiGame.group, true);
  uiGame.onShow = uiGameShow;

  /* 方向导航模式下焦点不移动，顶栏返回键够不着，索性不画，
   * 退出走“长按画布回主页” */
  uiTopBar(&uiGame, "贪吃蛇", NULL);
  lv_obj_t *content = uiContent(uiGame.scr, false);
  lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  /* 136px 内容区要放下「得分 + 112x88 画布 + 提示」三行（22+2+88+2+22=136），
   * 默认 6px 内边距会把提示行裁掉，这里收紧到 0 边距 / 2px 行距 */
  lv_obj_set_style_pad_all(content, 0, 0);
  lv_obj_set_style_pad_row(content, UI_SP_XS, 0);

  s_scoreLbl = uiLabel(content, "得分 0 · 最高 0", &ui_font_16, COL_TEXT);

  s_cv = lv_canvas_create(content);
  s_buf = uiGameCanvasBuf();
  lv_canvas_set_buffer(s_cv, s_buf, GW * CELL, GH * CELL, LV_IMG_CF_TRUE_COLOR);
  lv_obj_set_style_border_width(s_cv, 1, 0);
  lv_obj_set_style_border_color(s_cv, lv_color_hex(COL_LINE), 0);
  lv_obj_set_style_radius(s_cv, 6, 0);
  lv_obj_add_event_cb(s_cv, gameClickCb, LV_EVENT_CLICKED, NULL);
  lv_obj_add_event_cb(s_cv, gameLongPressCb, LV_EVENT_LONG_PRESSED, NULL);
  uiFocusable(s_cv, uiGame.group);

  s_hint = uiLabel(content, "点击暂停，长按返回", &ui_font_16, COL_MUTED);

  uiGame.first = s_cv;
  s_timer = lv_timer_create(gameTimerCb, GAME_TICK_MS, NULL);

  gameReset();
}
