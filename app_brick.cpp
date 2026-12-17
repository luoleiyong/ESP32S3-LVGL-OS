#include "ui_common.h"
#include "ui_canvas_mem.h"
#include "input.h"

/* 打砖块：112x88 画布，挡板由摇杆横向连续控制（inputJoyX 不做重复节流）。
 * 点击暂停/重来，长按回主页。 */

UiScreen uiBrick = {NULL, NULL, NULL, NULL};

#define BW      112
#define BH      88
#define BCOLS   5
#define BROWS   3
#define BK_W    20
#define BK_H    6
#define BK_GAP  2
#define BK_X0   2
#define BK_Y0   8
#define PAD_W   26
#define PAD_H   4
#define PAD_Y   (BH - 6)
#define BALL_W  3
#define BALL_SPD 2

/* 画布缓冲与另两个游戏共用（见 ui_canvas_mem.h） */
static uint16_t *s_buf = NULL;

static lv_obj_t *s_brickCv = NULL;
static lv_obj_t *s_brickScore = NULL;
static lv_obj_t *s_brickHint = NULL;
static lv_timer_t *s_brickTimer = NULL;

static bool s_brickAlive[BROWS][BCOLS];
static int s_padX = (BW - PAD_W) / 2;   /* 挡板左边界 */
static int s_ballX = BW / 2;
static int s_ballY = BH / 2;
static int s_ballDx = BALL_SPD;
static int s_ballDy = -BALL_SPD;
static int s_brickScoreVal = 0;
static int s_brickLives = 3;
static bool s_brickOver = false;
static bool s_brickPause = false;

static void brickDraw() {
  lv_color_t bg = lv_color_hex(COL_BG);
  for (int i = 0; i < BW * BH; i++) s_buf[i] = bg.full;

  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_opa = LV_OPA_COVER;
  d.radius = 2;

  /* 砖块：按行取主题色的不同明度，视觉分层 */
  const uint32_t rowColor[BROWS] = {uiAccentColor(), 0x0EA5E9, 0x8B5CF6};
  for (int r = 0; r < BROWS; r++) {
    d.bg_color = lv_color_hex(rowColor[r]);
    for (int c = 0; c < BCOLS; c++) {
      if (!s_brickAlive[r][c]) continue;
      lv_canvas_draw_rect(s_brickCv, BK_X0 + c * (BK_W + BK_GAP),
                          BK_Y0 + r * (BK_H + BK_GAP), BK_W, BK_H, &d);
    }
  }

  /* 挡板 */
  d.bg_color = lv_color_hex(COL_TEXT);
  d.radius = 2;
  lv_canvas_draw_rect(s_brickCv, s_padX, PAD_Y, PAD_W, PAD_H, &d);

  /* 球 */
  d.bg_color = lv_color_hex(0xE11D48);
  d.radius = 2;
  lv_canvas_draw_rect(s_brickCv, s_ballX, s_ballY, BALL_W, BALL_W, &d);

  lv_obj_invalidate(s_brickCv);
}

static void brickReset() {
  for (int r = 0; r < BROWS; r++)
    for (int c = 0; c < BCOLS; c++) s_brickAlive[r][c] = true;

  s_padX = (BW - PAD_W) / 2;
  s_ballX = BW / 2;
  s_ballY = BH / 2;
  s_ballDx = BALL_SPD;
  s_ballDy = -BALL_SPD;
  s_brickScoreVal = 0;
  s_brickLives = 3;
  s_brickOver = false;
  s_brickPause = false;

  lv_label_set_text(s_brickScore, "得分 0 · 生命 3");
  lv_label_set_text(s_brickHint, "暂停·长按退出");
  brickDraw();
}

static void brickOver() {
  s_brickOver = true;
  lv_label_set_text(s_brickHint, "结束·点击重来");
}

static void brickStep() {
  if (s_brickOver || s_brickPause) return;

  /* 摇杆连续控制挡板 */
  int8_t jx = inputJoyX();
  if (jx > 0) s_padX -= 7;
  else if (jx < 0) s_padX += 7;
  if (s_padX < 0) s_padX = 0;
  if (s_padX > BW - PAD_W) s_padX = BW - PAD_W;

  s_ballX += s_ballDx;
  s_ballY += s_ballDy;

  /* 左右墙 */
  if (s_ballX <= 0) { s_ballX = 0; s_ballDx = BALL_SPD; }
  if (s_ballX >= BW - BALL_W) { s_ballX = BW - BALL_W; s_ballDx = -BALL_SPD; }
  /* 顶部 */
  if (s_ballY <= 0) { s_ballY = 0; s_ballDy = BALL_SPD; }

  /* 挡板反弹 */
  if (s_ballY + BALL_W >= PAD_Y && s_ballY + BALL_W <= PAD_Y + PAD_H + 2 &&
      s_ballX + BALL_W >= s_padX && s_ballX <= s_padX + PAD_W && s_ballDy > 0) {
    s_ballDy = -BALL_SPD;
    /* 打在挡板边缘时给一点横向偏移，手感更活 */
    int hit = (s_ballX + BALL_W / 2) - (s_padX + PAD_W / 2);
    s_ballDx = (hit < -6) ? -BALL_SPD : (hit > 6) ? BALL_SPD : s_ballDx;
    s_ballY = PAD_Y - BALL_W;
  }

  /* 掉底 */
  if (s_ballY > BH) {
    s_brickLives--;
    if (s_brickLives <= 0) {
      brickOver();
    } else {
      s_ballX = s_padX + PAD_W / 2;
      s_ballY = BH / 2;
      s_ballDx = BALL_SPD;
      s_ballDy = -BALL_SPD;
    }
    char buf[40];
    snprintf(buf, sizeof(buf), "得分 %d · 生命 %d", s_brickScoreVal, s_brickLives);
    lv_label_set_text(s_brickScore, buf);
  }

  /* 砖块碰撞：命中即消，反弹一次后跳出 */
  for (int r = 0; r < BROWS; r++) {
    for (int c = 0; c < BCOLS; c++) {
      if (!s_brickAlive[r][c]) continue;

      int bx = BK_X0 + c * (BK_W + BK_GAP);
      int by = BK_Y0 + r * (BK_H + BK_GAP);

      if (s_ballX + BALL_W > bx && s_ballX < bx + BK_W &&
          s_ballY + BALL_W > by && s_ballY < by + BK_H) {
        s_brickAlive[r][c] = false;
        s_ballDy = -s_ballDy;
        s_brickScoreVal += 10;

        char buf[40];
        snprintf(buf, sizeof(buf), "得分 %d · 生命 %d", s_brickScoreVal, s_brickLives);
        lv_label_set_text(s_brickScore, buf);

        /* 全部清空 -> 通关，重置一局继续 */
        bool any = false;
        for (int rr = 0; rr < BROWS && !any; rr++)
          for (int cc = 0; cc < BCOLS && !any; cc++)
            if (s_brickAlive[rr][cc]) any = true;
        if (!any) {
          lv_label_set_text(s_brickHint, "通关！点击再来");
          s_brickOver = true;
        }
        brickDraw();
        return;
      }
    }
  }

  brickDraw();
}

static void brickTimerCb(lv_timer_t *t) {
  LV_UNUSED(t);
  if (lv_scr_act() != uiBrick.scr) return;
  brickStep();
}

static void brickClickCb(lv_event_t *e) {
  LV_UNUSED(e);
  if (s_brickOver) {
    brickReset();
  } else {
    s_brickPause = !s_brickPause;
    lv_label_set_text(s_brickHint, s_brickPause ? "已暂停 点击继续" : "暂停·长按退出");
  }
}

static void brickLongCb(lv_event_t *e) {
  LV_UNUSED(e);
  uiGoHome();
}

void uiBrickCreate() {
  uiBrick.scr = uiScreenCreate();
  uiBrick.group = lv_group_create();
  lv_group_set_wrap(uiBrick.group, true);
  /* 画布缓冲与其他游戏共用，每次进入必须重绘本页内容 */
  uiBrick.onShow = brickReset;

  uiTopBar(&uiBrick, "打砖块", NULL);

  lv_obj_t *content = uiContent(uiBrick.scr, false);
  lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_all(content, 0, 0);
  lv_obj_set_style_pad_row(content, UI_SP_XS, 0);

  s_brickScore = uiLabel(content, "得分 0 · 生命 3", &ui_font_16, COL_TEXT);

  s_brickCv = lv_canvas_create(content);
  s_buf = uiGameCanvasBuf();
  lv_canvas_set_buffer(s_brickCv, s_buf, BW, BH, LV_IMG_CF_TRUE_COLOR);
  lv_obj_set_style_border_width(s_brickCv, 1, 0);
  lv_obj_set_style_border_color(s_brickCv, lv_color_hex(COL_LINE), 0);
  lv_obj_set_style_radius(s_brickCv, 6, 0);
  lv_obj_add_event_cb(s_brickCv, brickClickCb, LV_EVENT_CLICKED, NULL);
  lv_obj_add_event_cb(s_brickCv, brickLongCb, LV_EVENT_LONG_PRESSED, NULL);
  uiFocusable(s_brickCv, uiBrick.group);

  s_brickHint = uiLabel(content, "点击暂停，长按返回", &ui_font_16, COL_MUTED);

  uiBrick.first = s_brickCv;
  s_brickTimer = lv_timer_create(brickTimerCb, 30, NULL);

  brickReset();
}
