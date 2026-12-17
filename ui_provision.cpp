#include "ui_provision.h"
#include "net.h"

#include <Arduino.h>
#include <string.h>

UiScreen uiProvision = {NULL, NULL, NULL, NULL};

static lv_obj_t *s_ssid = NULL;
static lv_obj_t *s_pass = NULL;
static lv_obj_t *s_ip = NULL;

/*
 * 配网引导页布局（128x160，content 从 y=24 开始，高 136）：
 *   card   (4,0)   120x60   -> 热点名 / 密码 / IP
 *   tip1   y=66    "连接本热点后"
 *   tip2   y=84    "浏览器打开 IP"
 *   button y=104..128  "继续使用"，底部留 8px 给焦点环
 */

static void continueCb(lv_event_t *e) {
  LV_UNUSED(e);
  uiNav(&uiHome, LV_SCR_LOAD_ANIM_MOVE_LEFT);
}

void uiProvisionRefresh() {
  if (!s_ssid) return;

  char buf[64];

  String ap = netApSSID();
  snprintf(buf, sizeof(buf), "热点 %s", ap.length() ? ap.c_str() : AP_SSID_PREFIX);
  lv_label_set_text(s_ssid, buf);

  if (strlen(AP_PASSWORD) >= 8) {
    snprintf(buf, sizeof(buf), "密码 %s", AP_PASSWORD);
  } else {
    snprintf(buf, sizeof(buf), "密码 开放");
  }
  lv_label_set_text(s_pass, buf);

  String ip = netApIP();
  snprintf(buf, sizeof(buf), "IP %s", ip.length() ? ip.c_str() : "192.168.4.1");
  lv_label_set_text(s_ip, buf);
}

void uiProvisionCreate() {
  uiProvision.scr = uiScreenCreate();
  uiProvision.group = lv_group_create();
  lv_group_set_wrap(uiProvision.group, true);
  uiProvision.onShow = uiProvisionRefresh;

  uiTopBar(&uiProvision, "配网引导", NULL);

  lv_obj_t *content = uiContent(uiProvision.scr, false);
  lv_obj_set_style_pad_all(content, 0, 0);

  lv_obj_t *card = uiCard(content, 120, 60);
  lv_obj_set_pos(card, 4, 0);
  lv_obj_set_style_pad_all(card, 2, 0);

  s_ssid = uiLabel(card, "热点", UI_FONT_BODY, COL_TEXT);
  lv_obj_set_pos(s_ssid, 0, 0);
  lv_obj_set_width(s_ssid, 116);
  lv_label_set_long_mode(s_ssid, LV_LABEL_LONG_SCROLL_CIRCULAR);

  s_pass = uiLabel(card, "密码", UI_FONT_BODY, COL_TEXT);
  lv_obj_set_pos(s_pass, 0, 19);
  lv_obj_set_width(s_pass, 116);
  lv_label_set_long_mode(s_pass, LV_LABEL_LONG_DOT);

  s_ip = uiLabel(card, "IP 192.168.4.1", UI_FONT_BODY, COL_MUTED);
  lv_obj_set_pos(s_ip, 0, 38);
  lv_obj_set_width(s_ip, 116);
  lv_label_set_long_mode(s_ip, LV_LABEL_LONG_DOT);

  lv_obj_t *tip1 = uiLabel(content, "连接本热点后", UI_FONT_BODY, COL_MUTED);
  lv_obj_align(tip1, LV_ALIGN_TOP_MID, 0, 66);

  lv_obj_t *tip2 = uiLabel(content, "浏览器打开 IP", UI_FONT_BODY, COL_MUTED);
  lv_obj_align(tip2, LV_ALIGN_TOP_MID, 0, 84);

  lv_obj_t *btn = uiButton(content, uiProvision.group, "继续使用", 104, 24, continueCb, NULL);
  lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, -8);
  uiProvision.first = btn;

  uiProvisionRefresh();
}
