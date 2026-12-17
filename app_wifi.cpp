#include "ui_common.h"
#include "net.h"
#include "ui_input.h"

#include <Arduino.h>
#include <string.h>
#include <ctype.h>

UiScreen uiWifi = {NULL, NULL, NULL, NULL};
UiScreen uiScan = {NULL, NULL, NULL, NULL};

/* 网络页状态卡片 */
static lv_obj_t *s_stat = NULL;
static lv_obj_t *s_rssi = NULL;
static lv_obj_t *s_ssid = NULL;
static lv_obj_t *s_ip = NULL;
static lv_obj_t *s_hint = NULL;

/* 扫描页列表 */
static lv_obj_t *s_scanList = NULL;
static lv_obj_t *s_scanFirst = NULL;
static lv_obj_t *s_rescanRow = NULL;
static lv_timer_t *s_scanTimer = NULL;
static uint32_t s_scanStartMs = 0;
static char s_pickSsid[33];

/* ---------------- 公共小工具 ---------------- */
static uint32_t rssiColor(int rssi) {
  if (rssi >= -60) return COL_OK;
  if (rssi >= -75) return COL_WARN;
  return COL_ERR;
}

static void setText(lv_obj_t *label, const char *text) {
  if (label) lv_label_set_text(label, text);
}

static void setTextColor(lv_obj_t *label, uint32_t color) {
  if (label) lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
}

static bool hasCjk(const char *s) {
  for (; s && *s; s++) {
    if ((uint8_t)*s >= 0x80) return true;
  }
  return false;
}

/* IP 等纯 ASCII 内容用 14px 数字字体，保证 15 位 IPv4 在 116px 内不裁切 */
static void setTextAutoFont(lv_obj_t *label, const char *text) {
  if (!label) return;
  lv_label_set_text(label, text);

  const lv_font_t *want = hasCjk(text) ? UI_FONT_BODY : UI_FONT_NUM;
  if (lv_obj_get_style_text_font(label, LV_PART_MAIN) != want) {
    lv_obj_set_style_text_font(label, want, 0);
  }
}

/* ---------------- 网络状态卡片 ---------------- */
void uiWifiRefresh() {
  if (!s_stat) return;

  if (netApActive()) {
    setText(s_stat, "配网热点");
    setTextColor(s_stat, COL_WARN);

    setText(s_rssi, "AP");
    setTextColor(s_rssi, COL_WARN);

    setText(s_ssid, netApSSID().c_str());
    setTextAutoFont(s_ip, netApIP().c_str());

    if (s_hint) {
      char hint[24];
      if (strlen(AP_PASSWORD) >= 8) {
        snprintf(hint, sizeof(hint), "密码 %s", AP_PASSWORD);
      } else {
        snprintf(hint, sizeof(hint), "开放热点");
      }
      setText(s_hint, hint);
    }
    return;
  }

  if (!netHasCreds()) {
    setText(s_stat, "未配置");
    setTextColor(s_stat, COL_WARN);
    setText(s_rssi, "");
    setText(s_ssid, "未配置网络");
    setTextAutoFont(s_ip, "");
    setText(s_hint, "请先配网");
    return;
  }

  if (netConnected()) {
    setText(s_stat, "已连接");
    setTextColor(s_stat, COL_OK);

    char buf[12];
    snprintf(buf, sizeof(buf), "%d", netRSSI());
    setText(s_rssi, buf);
    setTextColor(s_rssi, rssiColor(netRSSI()));

    setText(s_ssid, netSSID().c_str());
    setTextAutoFont(s_ip, netIP().c_str());
    setText(s_hint, "网页调光");
  } else {
    setText(s_stat, "未连接");
    setTextColor(s_stat, COL_MUTED);
    setText(s_rssi, "");
    setText(s_ssid, netSSID().c_str());
    setTextAutoFont(s_ip, "等待连接");
    setText(s_hint, "网页配网");
  }
}

/* ---------------- 网络诊断弹层 ---------------- */
static void formatMacGroups(const String &mac, char *out, size_t outSize) {
  char hex[13];
  int n = 0;

  for (size_t i = 0; i < mac.length() && n < 12; i++) {
    char c = mac.charAt(i);
    if (isxdigit((unsigned char)c)) {
      hex[n++] = (char)toupper((unsigned char)c);
    }
  }
  hex[n] = 0;

  if (n == 12) {
    /* A0:B1:C2:D3:E4:F5 -> "A0B1 C2D3 E4F5"，128px 下无需截断 */
    snprintf(out, outSize, "%c%c%c%c %c%c%c%c %c%c%c%c",
             hex[0], hex[1], hex[2], hex[3],
             hex[4], hex[5], hex[6], hex[7],
             hex[8], hex[9], hex[10], hex[11]);
  } else {
    snprintf(out, outSize, "%s", mac.c_str());
  }
}

void uiWifiShowDiagnostics(lv_group_t *parentGroup) {
  static const char *const keys[8] = {
    "状态", "SSID", "IP", "网关", "DNS", "MAC", "信号", "CH"
  };

  String v[8];
  bool ap = netApActive();
  bool sta = netConnected();

  if (ap) {
    v[0] = "配网热点";
    v[1] = netApSSID();
    v[2] = netApIP();
  } else if (sta) {
    v[0] = "已连接";
    v[1] = netSSID();
    v[2] = netIP();
  } else {
    v[0] = netHasCreds() ? "未连接" : "未配置";
    v[1] = netSSID();
    v[2] = "";
  }

  /* AP 状态优先：手动开热点时即使 STA 仍连接，也显示热点自身的网关信息 */
  if (ap) {
    v[3] = netApIP();   /* AP 模式网关即热点 IP */
    v[4] = "";
  } else if (sta) {
    v[3] = netGateway();
    v[4] = netDNS();
  } else {
    v[3] = "";
    v[4] = "";
  }

  char mac[20];
  formatMacGroups(netMAC(), mac, sizeof(mac));
  v[5] = mac;

  char buf[16];
  if (ap) {
    v[6] = "AP";
  } else if (sta) {
    snprintf(buf, sizeof(buf), "%d", netRSSI());
    v[6] = buf;
  } else {
    v[6] = "";
  }

  int ch = netChannel();
  if (ch > 0) {
    snprintf(buf, sizeof(buf), "%d", ch);
    v[7] = buf;
  } else {
    v[7] = "";
  }

  for (int i = 0; i < 8; i++) {
    if (v[i].length() == 0) v[i] = "--";
  }

  const char *vals[8];
  for (int i = 0; i < 8; i++) vals[i] = v[i].c_str();

  uiDialogOpenInfo("网络诊断", keys, (const char *const *)vals, 8,
                   parentGroup ? parentGroup : uiWifi.group);
}

/* ---------------- 网络操作菜单 ---------------- */
static void forgetConfirm(void *ud) {
  LV_UNUSED(ud);
  uiToast("正在重启");
  netForgetAndRestart();
}

static void opsAction(uint8_t index, void *ud) {
  LV_UNUSED(ud);

  switch (index) {
    case 0:
      if (netApActive()) {
        if (!netHasCreds()) {
          uiToast("请先配网");
          return;
        }
        netStopAP();
        uiToast("已关闭热点");
      } else {
        netStartAP();
        uiToast(netApActive() ? "已开启热点" : "开启失败");
      }
      uiWifiRefresh();
      break;

    case 1:
      if (!netHasCreds()) {
        uiToast("请先配网");
        return;
      }
      netReconnect();
      uiToast("正在连接");
      uiWifiRefresh();
      break;

    case 2:
      if (!netHasCreds()) {
        uiToast("请先配网");
        return;
      }
      uiDialogOpen("忘记网络", "清除已保存的网络并重启？",
                   "确认", forgetConfirm, NULL,
                   "取消", NULL, NULL, uiWifi.group);
      break;

    case 3:
      uiWifiShowDiagnostics(uiWifi.group);
      break;

    default:
      break;
  }
}

static void opsCb(lv_event_t *e) {
  LV_UNUSED(e);
  static const char *const kApOn[5] = {
    "关闭配网热点", "重新连接", "忘记网络", "网络诊断", "取消"
  };
  static const char *const kApOff[5] = {
    "开启配网热点", "重新连接", "忘记网络", "网络诊断", "取消"
  };
  uiMenuOpen("网络操作", netApActive() ? kApOn : kApOff, 5, opsAction, NULL, uiWifi.group);
}

/* ---------------- 扫描页 ---------------- */
static void scanListMessage(const char *text) {
  if (!s_scanList) return;
  lv_obj_clean(s_scanList);
  s_scanFirst = NULL;

  /* 列表对象被清空后，first 指针必须回退到常驻的“重新扫描”行，避免悬空 */
  uiScan.first = s_rescanRow;
  if (s_rescanRow && lv_scr_act() == uiScan.scr) lv_group_focus_obj(s_rescanRow);

  lv_obj_t *lbl = uiLabel(s_scanList, text, UI_FONT_BODY, COL_MUTED);
  lv_obj_set_width(lbl, LV_PCT(100));
  lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(lbl, LV_ALIGN_TOP_MID, 0, 8);
}

static void scanRowFocusCb(lv_event_t *e) {
  lv_obj_t *row = (lv_obj_t *)lv_event_get_target(e);
  lv_obj_scroll_to_view(row, LV_ANIM_ON);
}

static void scanRowClicked(lv_event_t *e) {
  int idx = (int)(intptr_t)lv_event_get_user_data(e);
  const NetScanEntry *n = netScanGet(idx);
  if (!n) return;

  strncpy(s_pickSsid, n->ssid, sizeof(s_pickSsid) - 1);
  s_pickSsid[sizeof(s_pickSsid) - 1] = 0;

  if (!n->enc) {
    if (netSetCredentials(s_pickSsid, "")) {
      uiToast("正在连接");
      uiWifiRefresh();
      uiNav(&uiWifi, LV_SCR_LOAD_ANIM_MOVE_RIGHT);
    } else {
      uiToast("保存失败");
    }
    return;
  }

  uiInputOpen("密码", "", 63, true, uiScan.group,
              [](const char *text, void *) {
                if (netSetCredentials(s_pickSsid, text)) {
                  uiToast("正在连接");
                  uiWifiRefresh();
                  uiNav(&uiWifi, LV_SCR_LOAD_ANIM_MOVE_RIGHT);
                } else {
                  uiToast("密码需 8 位以上");
                }
              }, NULL);
}

void uiScanPopulate() {
  if (!s_scanList) return;
  lv_obj_clean(s_scanList);
  s_scanFirst = NULL;

  int count = netScanReady() ? netScanCount() : 0;
  if (count <= 0) {
    scanListMessage("未发现网络");
    return;
  }

  const bool staConnected = netConnected();
  const String connectedSsid = staConnected ? netSSID() : String();

  for (int i = 0; i < count; i++) {
    const NetScanEntry *e = netScanGet(i);
    if (!e) continue;

    const uint32_t color = rssiColor(e->rssi);
    const bool connected = staConnected && connectedSsid == String(e->ssid);

    lv_obj_t *row = lv_obj_create(s_scanList);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_PCT(100), UI_ROW_H_S);
    lv_obj_set_style_bg_color(row, lv_color_hex(COL_SURFACE), 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(row, lv_color_hex(COL_SURFACE2), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_radius(row, UI_R_M, 0);
    lv_obj_set_style_pad_hor(row, 3, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    /* 0..16 信号图标；加密网络 16..32 锁；SSID 从 17/32 起 */
    lv_obj_t *icon = uiLabel(row, LV_SYMBOL_WIFI, UI_FONT_ICON, color);
    lv_obj_align(icon, LV_ALIGN_LEFT_MID, 0, 0);

    int nameX = 17;
    int nameW = 58;
    if (e->enc) {
      lv_obj_t *lock = uiLabel(row, "锁", UI_FONT_BODY, COL_MUTED);
      lv_obj_set_width(lock, 16);
      lv_obj_set_style_text_letter_space(lock, -2, 0);
      lv_obj_align(lock, LV_ALIGN_LEFT_MID, 16, 0);
      nameX = 32;
      nameW = 44;
    }

    lv_obj_t *name = uiLabel(row, e->ssid, UI_FONT_BODY, COL_TEXT);
    lv_obj_set_width(name, nameW);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, nameX, 0);

    char rssi[8];
    snprintf(rssi, sizeof(rssi), "%d", e->rssi);
    lv_obj_t *val = uiLabel(row, rssi, UI_FONT_NUM, color);
    lv_obj_set_width(val, 24);
    lv_label_set_long_mode(val, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(val, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(val, LV_ALIGN_LEFT_MID, 76, 0);

    if (connected) {
      lv_obj_t *ok = uiLabel(row, LV_SYMBOL_OK, UI_FONT_ICON, COL_OK);
      lv_obj_align(ok, LV_ALIGN_RIGHT_MID, 0, 0);
    }

    uiRowFocusable(row, uiScan.group);
    lv_obj_add_event_cb(row, scanRowClicked, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    lv_obj_add_event_cb(row, scanRowFocusCb, LV_EVENT_FOCUSED, NULL);

    if (!s_scanFirst) s_scanFirst = row;
  }

  if (s_scanFirst) {
    /* 底部留白，最后一个行焦点环滚动到列表底部时不被裁切 */
    lv_obj_t *sp = lv_obj_create(s_scanList);
    lv_obj_remove_style_all(sp);
    lv_obj_set_size(sp, LV_PCT(100), UI_SP_S);
    lv_obj_clear_flag(sp, LV_OBJ_FLAG_CLICKABLE);

    uiScan.first = s_scanFirst;
  } else {
    uiScan.first = s_rescanRow;
    scanListMessage("未发现网络");
  }
}

static void scanPollCb(lv_timer_t *t) {
  if (netScanRunning() && (millis() - s_scanStartMs) < 9000) return;

  lv_timer_del(t);
  s_scanTimer = NULL;

  if (!netScanReady()) {
    scanListMessage("扫描超时");
    uiToast("扫描超时");
    return;
  }

  uiScanPopulate();

  /* 扫描页在场（首次进入或重新扫描）时把焦点落到首个网络上；
   * 若用户已退出扫描页则只提示，不强行跳页。 */
  if (lv_scr_act() == uiScan.scr) {
    if (s_scanFirst) {
      lv_group_focus_obj(s_scanFirst);
      lv_obj_scroll_to_view(s_scanFirst, LV_ANIM_OFF);
    }
  } else {
    uiToast("扫描完成");
  }
}

static bool startScan() {
  if (!netApActive() && !netHasCreds()) {
    uiToast("请先配网");
    return false;
  }
  if (netScanRunning()) {
    uiToast("正在扫描");
    return false;
  }
  if (!netScanStart()) {
    uiToast("扫描失败");
    return false;
  }

  s_scanStartMs = millis();
  if (s_scanTimer) lv_timer_del(s_scanTimer);
  s_scanTimer = lv_timer_create(scanPollCb, 250, NULL);
  return true;
}

static void scanCb(lv_event_t *e) {
  LV_UNUSED(e);
  if (!startScan()) return;
  /* 先进扫描页展示加载态，扫描完成后在原页填充列表 */
  scanListMessage("正在扫描...");
  uiNav(&uiScan, LV_SCR_LOAD_ANIM_MOVE_LEFT);
}

static void rescanCb(lv_event_t *e) {
  LV_UNUSED(e);
  if (startScan()) scanListMessage("正在扫描...");
}

static void scanCreate() {
  uiScan.scr = uiScreenCreate();
  uiScan.group = lv_group_create();
  lv_group_set_wrap(uiScan.group, true);

  uiTopBar(&uiScan, "附近网络", &uiWifi);
  lv_obj_t *content = uiContent(uiScan.scr, false);
  lv_obj_set_style_pad_all(content, 4, 0);
  lv_obj_set_style_pad_row(content, 4, 0);
  lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

  s_rescanRow = uiRow(content, uiScan.group, "重新扫描", NULL, rescanCb, NULL);
  uiScan.first = s_rescanRow;

  s_scanList = lv_obj_create(content);
  lv_obj_remove_style_all(s_scanList);
  lv_obj_set_size(s_scanList, LV_PCT(100), 100);
  lv_obj_set_style_bg_opa(s_scanList, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_all(s_scanList, 0, 0);
  lv_obj_set_style_pad_row(s_scanList, UI_SP_XS, 0);
  lv_obj_set_flex_flow(s_scanList, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(s_scanList, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_scroll_dir(s_scanList, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(s_scanList, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_anim_time(s_scanList, UI_ANIM_SLOW, 0);

  scanListMessage("等待扫描");
}

/* ---------------- 网络页 ---------------- */
void uiWifiCreate() {
  uiWifi.scr = uiScreenCreate();
  uiWifi.group = lv_group_create();
  lv_group_set_wrap(uiWifi.group, true);
  uiWifi.onShow = uiWifiRefresh;

  uiTopBar(&uiWifi, "网络", &uiHome);

  lv_obj_t *content = uiContent(uiWifi.scr, false);
  lv_obj_set_style_pad_all(content, 4, 0);

  /* 状态卡片：0..78，四行（状态/信号、SSID、IP、密码提示），与下方操作行留 2px */
  lv_obj_t *card = uiCard(content, 120, 78);
  lv_obj_set_pos(card, 0, 0);
  lv_obj_set_style_pad_all(card, UI_SP_XS, 0);

  s_stat = uiLabel(card, "--", UI_FONT_BODY, COL_MUTED);
  lv_obj_set_pos(s_stat, 0, 0);
  lv_obj_set_width(s_stat, 76);
  lv_label_set_long_mode(s_stat, LV_LABEL_LONG_DOT);

  s_rssi = uiLabel(card, "", UI_FONT_BODY, COL_MUTED);
  lv_obj_align(s_rssi, LV_ALIGN_TOP_RIGHT, 0, 0);

  s_ssid = uiLabel(card, "--", UI_FONT_BODY, COL_TEXT);
  lv_obj_set_pos(s_ssid, 0, 18);
  lv_obj_set_width(s_ssid, 116);
  lv_label_set_long_mode(s_ssid, LV_LABEL_LONG_SCROLL_CIRCULAR);

  s_ip = uiLabel(card, "--", UI_FONT_BODY, COL_MUTED);
  lv_obj_set_pos(s_ip, 0, 36);
  lv_obj_set_width(s_ip, 116);
  lv_label_set_long_mode(s_ip, LV_LABEL_LONG_DOT);

  s_hint = uiLabel(card, "--", UI_FONT_BODY, COL_MUTED);
  lv_obj_set_pos(s_hint, 0, 54);
  lv_obj_set_width(s_hint, 116);
  lv_label_set_long_mode(s_hint, LV_LABEL_LONG_DOT);

  /* 操作入口：菜单内含 重新连接/忘记网络/网络诊断 */
  lv_obj_t *ops = uiRow(content, uiWifi.group, "网络操作", NULL, opsCb, NULL);
  lv_obj_align(ops, LV_ALIGN_TOP_MID, 0, 80);

  lv_obj_t *scan = uiRow(content, uiWifi.group, "扫描网络", NULL, scanCb, NULL);
  lv_obj_align(scan, LV_ALIGN_TOP_MID, 0, 104);

  uiWifi.first = ops;

  scanCreate();
  uiWifiRefresh();
}
