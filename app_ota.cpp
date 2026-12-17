#include "ui_common.h"
#include "net.h"

/* 在线更新（OTA）：展示浏览器上传固件的入口信息。
 * 真正的上传与写 flash 在 web.cpp 的 /update 端点完成，
 * 这里只负责把地址清楚地告诉用户。 */

UiScreen uiOta = {NULL, NULL, NULL, NULL};

static lv_obj_t *s_vVersion = NULL;
static lv_obj_t *s_addr = NULL;

static void uiOtaRefresh() {
  String ip = netApActive() ? netApIP() : netIP();
  if (ip.length() == 0) ip = "--";

  lv_label_set_text(s_vVersion, APP_VERSION);

  char buf[40];
  snprintf(buf, sizeof(buf), "http://%s/update", ip.c_str());
  lv_label_set_text(s_addr, buf);
}

void uiOtaCreate() {
  uiOta.scr = uiScreenCreate();
  uiOta.group = lv_group_create();
  lv_group_set_wrap(uiOta.group, true);
  uiOta.onShow = uiOtaRefresh;

  uiTopBar(&uiOta, "在线更新", &uiHome);
  lv_obj_t *content = uiContent(uiOta.scr, false);
  lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(content, UI_SP_XS, 0);

  uiInfoRow(content, uiOta.group, "版本", &s_vVersion);

  lv_obj_t *card = uiCard(content, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(card, UI_SP_XS, 0);

  lv_obj_t *t1 = uiLabel(card, "浏览器打开", &ui_font_16, COL_MUTED);
  lv_obj_set_width(t1, LV_PCT(100));

  /* 地址用纯 ASCII 数字字体 + 自动换行，长 IP 也不溢出 */
  s_addr = uiLabel(card, "http://--/update", UI_FONT_NUM, COL_TEXT);
  lv_obj_set_width(s_addr, LV_PCT(100));
  lv_label_set_long_mode(s_addr, LV_LABEL_LONG_WRAP);

  lv_obj_t *t2 = uiLabel(card, "选择 .bin 固件上传", &ui_font_16, COL_TEXT);
  lv_obj_set_width(t2, LV_PCT(100));
  lv_obj_t *t3 = uiLabel(card, "更新中不要断电", &ui_font_16, COL_WARN);
  lv_obj_set_width(t3, LV_PCT(100));

  uiOtaRefresh();
}
