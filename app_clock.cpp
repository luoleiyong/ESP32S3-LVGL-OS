#include "ui_common.h"
#include "net.h"

UiScreen uiClock = {NULL, NULL, NULL, NULL};

static lv_obj_t *s_clockTime = NULL;
static lv_obj_t *s_clockDate = NULL;
static lv_obj_t *s_clockStatus = NULL;
static lv_obj_t *s_clockBar = NULL;

static const char *kWeek[7] = {"日", "一", "二", "三", "四", "五", "六"};

static void syncCb(lv_event_t *e) {
  LV_UNUSED(e);
  netSyncTime();
  uiToast("正在同步");
}

void uiClockTick() {
  if (!s_clockTime) return;

  struct tm t;
  char buf[32];

  if (netGetTime(&t)) {
    snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
    lv_label_set_text(s_clockTime, buf);

    snprintf(buf, sizeof(buf), "%d月%d日", t.tm_mon + 1, t.tm_mday);
    lv_label_set_text(s_clockDate, buf);

    snprintf(buf, sizeof(buf), "星期%s 已同步", kWeek[t.tm_wday]);
    lv_label_set_text(s_clockStatus, buf);
    lv_obj_set_style_text_color(s_clockStatus, lv_color_hex(COL_OK), 0);

    lv_bar_set_value(s_clockBar, t.tm_sec, LV_ANIM_ON);
  } else {
    lv_label_set_text(s_clockTime, "--:--");
    lv_label_set_text(s_clockDate, "等待同步");
    lv_label_set_text(s_clockStatus, "未同步");
    lv_obj_set_style_text_color(s_clockStatus, lv_color_hex(COL_MUTED), 0);
    lv_bar_set_value(s_clockBar, 0, LV_ANIM_OFF);
  }
}

void uiClockCreate() {
  uiClock.scr = uiScreenCreate();
  uiClock.group = lv_group_create();
  lv_group_set_wrap(uiClock.group, true);
  uiClock.onShow = uiClockTick;

  uiTopBar(&uiClock, "时钟", &uiHome);
  lv_obj_t *content = uiContent(uiClock.scr, false);
  lv_obj_set_style_pad_all(content, 4, 0);

  lv_obj_t *card = uiCard(content, 116, 62);
  lv_obj_align(card, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_style_pad_all(card, 0, 0);

  s_clockTime = uiLabel(card, "--:--", &lv_font_montserrat_32, COL_TEXT);
  lv_obj_align(s_clockTime, LV_ALIGN_TOP_MID, 0, 2);

  s_clockDate = uiLabel(card, "等待同步", &ui_font_16, COL_MUTED);
  lv_obj_align(s_clockDate, LV_ALIGN_TOP_MID, 0, 42);

  s_clockBar = lv_bar_create(content);
  lv_obj_set_size(s_clockBar, 106, 4);
  lv_obj_align(s_clockBar, LV_ALIGN_TOP_MID, 0, 64);
  lv_bar_set_range(s_clockBar, 0, 59);
  lv_obj_set_style_bg_color(s_clockBar, lv_color_hex(COL_SURFACE2), LV_PART_MAIN);
  lv_obj_add_style(s_clockBar, uiStyleAccentBg(), LV_PART_INDICATOR);
  lv_obj_set_style_radius(s_clockBar, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_radius(s_clockBar, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_set_style_anim_time(s_clockBar, 200, 0);

  s_clockStatus = uiLabel(content, "未同步", &ui_font_16, COL_MUTED);
  lv_obj_align(s_clockStatus, LV_ALIGN_TOP_MID, 0, 72);

  lv_obj_t *btn = uiButton(content, uiClock.group, "立即同步", 106, 22, syncCb, NULL);
  lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, 98);

  uiClock.first = btn;
}
