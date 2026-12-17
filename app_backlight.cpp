#include "ui_common.h"
#include "settings.h"
#include "backlight.h"
#include "input.h"

UiScreen uiBright = {NULL, NULL, NULL, NULL};

static lv_obj_t *s_arc = NULL;
static lv_obj_t *s_percent = NULL;
static lv_obj_t *s_slider = NULL;
static lv_timer_t *s_saveTimer = NULL;
static bool s_updating = false;

static void saveTimerCb(lv_timer_t *t) {
  lv_timer_del(t);
  s_saveTimer = NULL;
  cfgSaveBrightness();
}

static void markSave() {
  if (!s_saveTimer) s_saveTimer = lv_timer_create(saveTimerCb, 800, NULL);
}

static void brightApply(uint8_t value, bool save) {
  if (value < 5) value = 5;
  if (value > 100) value = 100;

  inputActivity();
  blSetPercent(value);

  s_updating = true;
  lv_arc_set_value(s_arc, value);
  lv_slider_set_value(s_slider, value, LV_ANIM_OFF);
  lv_label_set_text_fmt(s_percent, "%d%%", value);
  s_updating = false;

  if (save) {
    g_cfg.brightness = value;
    markSave();
  }
}

static void sliderCb(lv_event_t *e) {
  LV_UNUSED(e);
  if (s_updating) return;
  brightApply((uint8_t)lv_slider_get_value(s_slider), true);
}

static void sliderReleasedCb(lv_event_t *e) {
  LV_UNUSED(e);
  if (s_saveTimer) {
    lv_timer_del(s_saveTimer);
    s_saveTimer = NULL;
  }
  cfgSaveBrightness();
}

static void presetCb(lv_event_t *e) {
  uint8_t value = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
  brightApply(value, true);
}

void uiBrightRefresh() {
  brightApply(g_cfg.brightness, false);
}

void uiBrightCreate() {
  uiBright.scr = uiScreenCreate();
  uiBright.group = lv_group_create();
  lv_group_set_wrap(uiBright.group, true);
  uiBright.onShow = uiBrightRefresh;

  uiTopBar(&uiBright, "背光", &uiHome);
  lv_obj_t *content = uiContent(uiBright.scr, false);

  s_arc = lv_arc_create(content);
  lv_obj_set_size(s_arc, 62, 62);
  lv_obj_align(s_arc, LV_ALIGN_TOP_MID, 0, 0);
  lv_arc_set_rotation(s_arc, 0);
  lv_arc_set_bg_angles(s_arc, 135, 45);
  lv_arc_set_range(s_arc, 5, 100);
  lv_obj_set_style_arc_width(s_arc, 6, LV_PART_MAIN);
  lv_obj_set_style_arc_color(s_arc, lv_color_hex(COL_SURFACE2), LV_PART_MAIN);
  lv_obj_set_style_arc_width(s_arc, 6, LV_PART_INDICATOR);
  lv_obj_add_style(s_arc, uiStyleAccentArc(), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(s_arc, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_clear_flag(s_arc, LV_OBJ_FLAG_CLICKABLE);

  s_percent = uiLabel(s_arc, "80%", &lv_font_montserrat_24, COL_TEXT);
  lv_obj_center(s_percent);

  s_slider = lv_slider_create(content);
  lv_obj_set_width(s_slider, 106);
  lv_obj_set_height(s_slider, 8);
  lv_obj_align(s_slider, LV_ALIGN_TOP_MID, 0, 64);
  lv_slider_set_range(s_slider, 5, 100);
  lv_obj_set_style_bg_color(s_slider, lv_color_hex(COL_SURFACE2), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(s_slider, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_add_style(s_slider, uiStyleAccentBg(), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(s_slider, lv_color_hex(COL_TEXT), LV_PART_KNOB);
  lv_obj_set_style_radius(s_slider, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_radius(s_slider, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_set_style_radius(s_slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
  lv_obj_add_event_cb(s_slider, sliderCb, LV_EVENT_VALUE_CHANGED, NULL);
  lv_obj_add_event_cb(s_slider, sliderReleasedCb, LV_EVENT_RELEASED, NULL);
  uiFocusable(s_slider, uiBright.group);

  lv_obj_t *presets = lv_obj_create(content);
  lv_obj_remove_style_all(presets);
  lv_obj_set_size(presets, 116, 24);
  lv_obj_align(presets, LV_ALIGN_TOP_MID, 0, 78);
  lv_obj_set_style_bg_opa(presets, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_column(presets, 6, 0);
  lv_obj_set_flex_flow(presets, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(presets, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(presets, LV_OBJ_FLAG_SCROLLABLE);

  static const char *names[3] = {"低", "中", "高"};
  static const uint8_t values[3] = {25, 60, 100};
  for (int i = 0; i < 3; i++) {
    uiButton(presets, uiBright.group, names[i], 34, 24, presetCb, (void *)(uintptr_t)values[i]);
  }

  lv_obj_t *hint = uiLabel(content, "按下调节", &ui_font_16, COL_MUTED);
  lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 104);

  uiBright.first = s_slider;
}
