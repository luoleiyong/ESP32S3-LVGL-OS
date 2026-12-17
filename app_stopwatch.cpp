#include "ui_common.h"

UiScreen uiStopwatch = {NULL, NULL, NULL, NULL};

static lv_obj_t *s_swTime = NULL;
static lv_obj_t *s_swStatus = NULL;
static lv_obj_t *s_swStartLabel = NULL;
static lv_obj_t *s_swLap = NULL;
static lv_timer_t *s_swTimer = NULL;

static uint32_t s_accum = 0;
static uint32_t s_startAt = 0;
static bool s_running = false;

/* 最近一次计次（分段）时长，0 表示还没有计次 */
static uint32_t s_lap = 0;

static uint32_t swElapsed() {
  return s_accum + (s_running ? (millis() - s_startAt) : 0);
}

static void swRefresh() {
  uint32_t ms = swElapsed();

  char buf[16];
  snprintf(buf, sizeof(buf), "%02u:%02u.%02u",
           (unsigned)(ms / 60000),
           (unsigned)((ms / 1000) % 60),
           (unsigned)((ms / 10) % 100));
  lv_label_set_text(s_swTime, buf);

  if (s_running) {
    lv_label_set_text(s_swStatus, "运行中");
    lv_obj_set_style_text_color(s_swStatus, lv_color_hex(uiAccentTextColor()), 0);
    lv_label_set_text(s_swStartLabel, "暂停");
  } else {
    lv_label_set_text(s_swStatus, ms > 0 ? "已暂停" : "待开始");
    lv_obj_set_style_text_color(s_swStatus, lv_color_hex(COL_MUTED), 0);
    lv_label_set_text(s_swStartLabel, ms > 0 ? "继续" : "开始");
  }

  if (s_lap > 0) {
    snprintf(buf, sizeof(buf), "上次 %02u:%02u.%02u",
             (unsigned)(s_lap / 60000),
             (unsigned)((s_lap / 1000) % 60),
             (unsigned)((s_lap / 10) % 100));
    lv_label_set_text(s_swLap, buf);
  } else {
    lv_label_set_text(s_swLap, "上次 --:--.--");
  }
  lv_obj_set_style_text_color(s_swLap, lv_color_hex(COL_MUTED), 0);
}

static void startCb(lv_event_t *e) {
  LV_UNUSED(e);

  if (s_running) {
    s_accum += millis() - s_startAt;
    s_running = false;
  } else {
    s_startAt = millis();
    s_running = true;
  }
  swRefresh();
}

static void lapCb(lv_event_t *e) {
  LV_UNUSED(e);

  uint32_t ms = swElapsed();
  if (ms == 0) {
    uiToast("先开始计时");
    return;
  }
  if (s_lap > 0 && ms > s_lap) {
    s_lap = ms - s_lap;
  } else {
    s_lap = ms;
  }
  swRefresh();
  uiToast("已计次");
}

static void resetCb(lv_event_t *e) {
  LV_UNUSED(e);
  s_running = false;
  s_accum = 0;
  s_lap = 0;
  swRefresh();
}

static void swTimerCb(lv_timer_t *t) {
  LV_UNUSED(t);
  if (s_running && lv_scr_act() == uiStopwatch.scr) swRefresh();
}

void uiStopwatchCreate() {
  uiStopwatch.scr = uiScreenCreate();
  uiStopwatch.group = lv_group_create();
  lv_group_set_wrap(uiStopwatch.group, true);
  uiStopwatch.onShow = swRefresh;

  uiTopBar(&uiStopwatch, "秒表", &uiHome);
  lv_obj_t *content = uiContent(uiStopwatch.scr, false);
  lv_obj_set_style_pad_all(content, 4, 0);

  s_swTime = uiLabel(content, "00:00.00", &lv_font_montserrat_24, COL_TEXT);
  lv_obj_align(s_swTime, LV_ALIGN_TOP_MID, 0, 16);

  s_swStatus = uiLabel(content, "待开始", &ui_font_16, COL_MUTED);
  lv_obj_align(s_swStatus, LV_ALIGN_TOP_MID, 0, 52);

  s_swLap = uiLabel(content, "上次 --:--.--", &ui_font_16, COL_MUTED);
  lv_obj_align(s_swLap, LV_ALIGN_TOP_MID, 0, 74);

  lv_obj_t *row = lv_obj_create(content);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, 116, 24);
  lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 94);
  lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_column(row, 4, 0);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *start = uiButton(row, uiStopwatch.group, "开始", 36, 24, startCb, NULL);
  s_swStartLabel = lv_obj_get_child(start, 0);

  uiButton(row, uiStopwatch.group, "计次", 36, 24, lapCb, NULL);
  uiButton(row, uiStopwatch.group, "清零", 36, 24, resetCb, NULL);

  uiStopwatch.first = start;

  s_swTimer = lv_timer_create(swTimerCb, 50, NULL);
  swRefresh();
}
