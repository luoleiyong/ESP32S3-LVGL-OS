#include "ui_common.h"
#include "settings.h"
#include "backlight.h"
#include "input.h"

UiScreen uiSettings = {NULL, NULL, NULL, NULL};

static lv_obj_t *s_dots[4];
static lv_obj_t *s_timeoutValue = NULL;

static const uint32_t kPalette[4] = {0x2DD4BF, 0x60A5FA, 0xFBBF24, 0xF472B6};
static const char *kTimeoutNames[4] = {"关闭", "30秒", "60秒", "120秒"};

void uiSettingsRefresh() {
  for (int i = 0; i < 4; i++) {
    lv_obj_set_style_border_width(s_dots[i], (g_cfg.theme == i) ? 2 : 0, 0);
    lv_obj_set_style_border_color(s_dots[i], lv_color_hex(COL_TEXT), 0);
    /* 焦点环跟随主题色，避免白环在浅色圆点上不明显 */
    lv_obj_set_style_outline_color(s_dots[i], lv_color_hex(uiAccentColor()), LV_STATE_FOCUSED);
  }
  if (s_timeoutValue) lv_label_set_text(s_timeoutValue, kTimeoutNames[g_cfg.timeoutIdx]);
}

/* 主题切换直接同步执行。
 * uiSetAccent() 只改样式里的颜色值并让当前页重绘一次，不做整树刷新，
 * 因此放在 LV_EVENT_CLICKED 回调里是安全的（不再需要 lv_async_call 延后）。 */
static void themeCb(lv_event_t *e) {
  uint8_t index = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
  if (index > 3) return;

  if (index == g_cfg.theme) {
    uiToast("已是当前主题");
    return;
  }

  g_cfg.theme = index;
  uiSetAccent(index);
  uiSettingsRefresh();
  cfgSave();
  uiToast("主题已应用");
}

static void timeoutCb(lv_event_t *e) {
  LV_UNUSED(e);
  g_cfg.timeoutIdx = (g_cfg.timeoutIdx + 1) % 4;
  cfgSave();
  uiSettingsRefresh();
  uiToast("已保存");
}

static void resetCb(lv_event_t *e) {
  LV_UNUSED(e);

  g_cfg.brightness = 80;
  g_cfg.theme = 0;
  g_cfg.timeoutIdx = 2;

  uiSetAccent(0);
  blSetPercent(g_cfg.brightness);
  inputResetActivity();
  uiSettingsRefresh();

  cfgSave();
  uiToast("已恢复默认");
}

void uiSettingsCreate() {
  uiSettings.scr = uiScreenCreate();
  uiSettings.group = lv_group_create();
  lv_group_set_wrap(uiSettings.group, true);
  uiSettings.onShow = uiSettingsRefresh;

  uiTopBar(&uiSettings, "设置", &uiHome);
  lv_obj_t *content = uiContent(uiSettings.scr, true);
  lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_top(content, UI_SP_S, 0);
  lv_obj_set_style_pad_bottom(content, UI_SP_L, 0);
  lv_obj_set_style_pad_row(content, UI_SP_S, 0);

  lv_obj_t *title = uiLabel(content, "主题色", &ui_font_16, COL_MUTED);
  lv_obj_set_width(title, LV_PCT(100));

  lv_obj_t *dots = lv_obj_create(content);
  lv_obj_remove_style_all(dots);
  lv_obj_set_size(dots, LV_PCT(100), 24);
  lv_obj_set_style_bg_opa(dots, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_column(dots, 8, 0);
  lv_obj_set_flex_flow(dots, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(dots, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_clear_flag(dots, LV_OBJ_FLAG_SCROLLABLE);

  for (int i = 0; i < 4; i++) {
    lv_obj_t *dot = lv_obj_create(dots);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, 20, 20);
    lv_obj_set_style_bg_color(dot, lv_color_hex(kPalette[i]), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(dot, (g_cfg.theme == i) ? 2 : 0, 0);
    lv_obj_set_style_border_color(dot, lv_color_hex(COL_TEXT), 0);
    lv_obj_set_style_outline_width(dot, 2, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_pad(dot, 2, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_color(dot, lv_color_hex(uiAccentColor()), LV_STATE_FOCUSED);
    lv_obj_add_flag(dot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(dot, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    /* 色点不能保留默认的 SCROLLABLE：摇杆长按可滚动对象会让 LVGL
     * 进入编辑模式，之后方向输入只发按键、焦点框再也移不动。 */
    lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(dot, themeCb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    lv_group_add_obj(uiSettings.group, dot);
    s_dots[i] = dot;
  }

  /* 行宽 116px 放不下「自动息屏」+「60秒」，缩短成「息屏」避免左右文字挤压 */
  lv_obj_t *timeoutRow = uiRow(content, uiSettings.group, "息屏", kTimeoutNames[g_cfg.timeoutIdx],
                               timeoutCb, NULL);
  s_timeoutValue = lv_obj_get_child(timeoutRow, 1);

  uiRow(content, uiSettings.group, "恢复默认", NULL, resetCb, NULL);

  lv_obj_t *hint1 = uiLabel(content, "摇杆选择", UI_FONT_BODY, COL_MUTED);
  lv_obj_set_width(hint1, LV_PCT(100));
  lv_obj_set_style_text_align(hint1, LV_TEXT_ALIGN_CENTER, 0);

  /* 尾部留白：内容轻微可滚动，保证最后一个焦点环不被裁切 */
  lv_obj_t *sp = lv_obj_create(content);
  lv_obj_remove_style_all(sp);
  lv_obj_set_size(sp, LV_PCT(100), UI_SP_S);
  lv_obj_clear_flag(sp, LV_OBJ_FLAG_CLICKABLE);

  uiSettings.first = s_dots[0];
}
