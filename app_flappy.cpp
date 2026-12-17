#include "ui_common.h"
#include "ui_canvas_mem.h"
#include "esp_system.h"

/* 像素鸟：112x88 画布，点击让鸟上跳，穿过管道得分。
 * 长按回主页。重力与跳跃速度按 30ms 帧调好，手感接近原版。 */

UiScreen uiFlappy = {NULL, NULL, NULL, NULL};

#define FW        112
#define FH        88
#define BIRD_X    26
#define BIRD_SZ   8
#define GROUND_Y  (FH - 6)
#define PIPE_W    12
#define PIPE_GAP  34
#define GRAVITY   2
#define JUMP     (-7)
#define MAX_FALL  6
#define FRAME_MS  30

/* 画布缓冲与另两个游戏共用（见 ui_canvas_mem.h） */
static uint16_t *s_buf = NULL;

static lv_obj_t *s_flapCv = NULL;
static lv_obj_t *s_flapScore = NULL;
static lv_obj_t *s_flapHint = NULL;
static lv_timer_t *s_flapTimer = NULL;

static int s_birdY = FH / 2;
static int s_birdV = 0;
static int s_pipes[2][2];      /* [x, gapTop] */
static int s_flapScoreVal = 0;
static int s_flapBest = 0;
static bool s_flapOver = false;
static bool s_started = false;

static void flapDraw() {
  lv_color_t sky = lv_color_hex(0xE8F4FD);
  for (int i = 0; i < FW * FH; i++) s_buf[i] = sky.full;

  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_opa = LV_OPA_COVER;
  d.radius = 0;

  /* 地面 */
  d.bg_color = lv_color_hex(0xC7D2DE);
  lv_canvas_draw_rect(s_flapCv, 0, GROUND_Y, FW, FH - GROUND_Y, &d);

  /* 管道 */
  d.bg_color = lv_color_hex(0x22C55E);
  d.radius = 2;
  for (int i = 0; i < 2; i++) {
    int px = s_pipes[i][0];
    int gy = s_pipes[i][1];
    if (px <= -PIPE_W) continue;
    lv_canvas_draw_rect(s_flapCv, px, 0, PIPE_W, gy, &d);
    lv_canvas_draw_rect(s_flapCv, px, gy + PIPE_GAP, PIPE_W, GROUND_Y - gy - PIPE_GAP, &d);
  }

  /* 鸟：身体 + 眼睛 + 嘴 */
  d.bg_color = lv_color_hex(0xF59E0B);
  d.radius = 3;
  lv_canvas_draw_rect(s_flapCv, BIRD_X, s_birdY, BIRD_SZ, BIRD_SZ, &d);
  d.bg_color = lv_color_hex(0xFFFFFF);
  d.radius = 1;
  lv_canvas_draw_rect(s_flapCv, BIRD_X + 4, s_birdY + 2, 3, 3, &d);
  d.bg_color = lv_color_hex(0x111827);
  lv_canvas_draw_rect(s_flapCv, BIRD_X + 5, s_birdY + 3, 1, 1, &d);
  d.bg_color = lv_color_hex(0xEF4444);
  lv_canvas_draw_rect(s_flapCv, BIRD_X + BIRD_SZ, s_birdY + 4, 3, 2, &d);

  lv_obj_invalidate(s_flapCv);
}

static void flapReset() {
  s_birdY = FH / 2;
  s_birdV = 0;
  s_flapScoreVal = 0;
  s_flapOver = false;
  s_started = false;

  s_pipes[0][0] = FW + 20;
  s_pipes[0][1] = 18;
  s_pipes[1][0] = FW + 20 + 56;
  s_pipes[1][1] = 26;

  char buf[40];
  snprintf(buf, sizeof(buf), "得分 0 · 最高 %d", s_flapBest);
  lv_label_set_text(s_flapScore, buf);
  lv_label_set_text(s_flapHint, "点击起飞");
  flapDraw();
}

static void flapOver() {
  s_flapOver = true;
  if (s_flapScoreVal > s_flapBest) s_flapBest = s_flapScoreVal;
  lv_label_set_text(s_flapHint, "撞了·点击重来");
}

static void flapStep() {
  if (s_flapOver) return;

  if (!s_started) {
    /* 起飞前轻轻上下浮动，提示可以点击 */
    s_birdY = FH / 2 + ((millis() / 200) % 4) - 2;
    flapDraw();
    return;
  }

  s_birdV += GRAVITY;
  if (s_birdV > MAX_FALL) s_birdV = MAX_FALL;
  s_birdY += s_birdV;

  /* 地面 / 顶部 */
  if (s_birdY + BIRD_SZ >= GROUND_Y) { s_birdY = GROUND_Y - BIRD_SZ; flapOver(); flapDraw(); return; }
  if (s_birdY < 0) { s_birdY = 0; s_birdV = 0; }

  for (int i = 0; i < 2; i++) {
    int px = s_pipes[i][0];
    if (px > -PIPE_W) s_pipes[i][0] = px - 2;

    /* 出屏后从右侧重新生成，缺口随机 */
    if (s_pipes[i][0] <= -PIPE_W) {
      s_pipes[i][0] += 112;
      s_pipes[i][1] = 10 + (int)(esp_random() % (GROUND_Y - PIPE_GAP - 20));
    }

    /* 计分：管道中心刚过鸟头 */
    if (px + PIPE_W == BIRD_X) {
      s_flapScoreVal++;
      char buf[40];
      snprintf(buf, sizeof(buf), "得分 %d · 最高 %d", s_flapScoreVal, s_flapBest);
      lv_label_set_text(s_flapScore, buf);
    }

    /* 碰撞 */
    if (BIRD_X + BIRD_SZ > s_pipes[i][0] && BIRD_X < s_pipes[i][0] + PIPE_W) {
      int gy = s_pipes[i][1];
      if (s_birdY < gy || s_birdY + BIRD_SZ > gy + PIPE_GAP) {
        flapOver();
        flapDraw();
        return;
      }
    }
  }

  flapDraw();
}

static void flapTimerCb(lv_timer_t *t) {
  LV_UNUSED(t);
  if (lv_scr_act() != uiFlappy.scr) return;
  flapStep();
}

static void flapClickCb(lv_event_t *e) {
  LV_UNUSED(e);
  if (s_flapOver) {
    flapReset();
    return;
  }
  s_started = true;
  s_birdV = JUMP;
  lv_label_set_text(s_flapHint, "长按退出");
}

static void flapLongCb(lv_event_t *e) {
  LV_UNUSED(e);
  uiGoHome();
}

void uiFlappyCreate() {
  uiFlappy.scr = uiScreenCreate();
  uiFlappy.group = lv_group_create();
  lv_group_set_wrap(uiFlappy.group, true);
  /* 画布缓冲与其他游戏共用，每次进入必须重绘本页内容 */
  uiFlappy.onShow = flapReset;

  uiTopBar(&uiFlappy, "像素鸟", NULL);

  lv_obj_t *content = uiContent(uiFlappy.scr, false);
  lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_all(content, 0, 0);
  lv_obj_set_style_pad_row(content, UI_SP_XS, 0);

  s_flapScore = uiLabel(content, "得分 0 · 最高 0", &ui_font_16, COL_TEXT);

  s_flapCv = lv_canvas_create(content);
  s_buf = uiGameCanvasBuf();
  lv_canvas_set_buffer(s_flapCv, s_buf, FW, FH, LV_IMG_CF_TRUE_COLOR);
  lv_obj_set_style_border_width(s_flapCv, 1, 0);
  lv_obj_set_style_border_color(s_flapCv, lv_color_hex(COL_LINE), 0);
  lv_obj_set_style_radius(s_flapCv, 6, 0);
  lv_obj_add_event_cb(s_flapCv, flapClickCb, LV_EVENT_CLICKED, NULL);
  lv_obj_add_event_cb(s_flapCv, flapLongCb, LV_EVENT_LONG_PRESSED, NULL);
  uiFocusable(s_flapCv, uiFlappy.group);

  s_flapHint = uiLabel(content, "点击起飞，长按返回", &ui_font_16, COL_MUTED);

  uiFlappy.first = s_flapCv;
  s_flapTimer = lv_timer_create(flapTimerCb, FRAME_MS, NULL);

  flapReset();
}
