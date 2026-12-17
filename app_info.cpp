#include "ui_common.h"

UiScreen uiInfo = {NULL, NULL, NULL, NULL};

static lv_obj_t *s_vChip = NULL;
static lv_obj_t *s_vCores = NULL;
static lv_obj_t *s_vFreq = NULL;
static lv_obj_t *s_vFlash = NULL;
static lv_obj_t *s_vPsram = NULL;
static lv_obj_t *s_vHeap = NULL;
static lv_obj_t *s_vUptime = NULL;
static lv_obj_t *s_vLvgl = NULL;
static lv_obj_t *s_vVersion = NULL;

void uiInfoRefresh() {
  char buf[48];

  lv_label_set_text(s_vChip, String(ESP.getChipModel()).c_str());

  snprintf(buf, sizeof(buf), "%d 核", ESP.getChipCores());
  lv_label_set_text(s_vCores, buf);

  snprintf(buf, sizeof(buf), "%u MHz", (unsigned)getCpuFrequencyMhz());
  lv_label_set_text(s_vFreq, buf);

  snprintf(buf, sizeof(buf), "%u MB", (unsigned)(ESP.getFlashChipSize() / 1048576));
  lv_label_set_text(s_vFlash, buf);

  size_t psram = ESP.getPsramSize();
  if (psram > 0) {
    snprintf(buf, sizeof(buf), "%u MB", (unsigned)(psram / 1048576));
    lv_label_set_text(s_vPsram, buf);
  } else {
    lv_label_set_text(s_vPsram, "无");
  }

  snprintf(buf, sizeof(buf), "%u KB", (unsigned)(ESP.getFreeHeap() / 1024));
  lv_label_set_text(s_vHeap, buf);

  uint32_t sec = millis() / 1000;
  snprintf(buf, sizeof(buf), "%u:%02u:%02u",
           (unsigned)(sec / 3600), (unsigned)((sec / 60) % 60), (unsigned)(sec % 60));
  lv_label_set_text(s_vUptime, buf);

  snprintf(buf, sizeof(buf), "%d.%d.%d", LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH);
  lv_label_set_text(s_vLvgl, buf);

  lv_label_set_text(s_vVersion, APP_VERSION);
}

static void refreshCb(lv_event_t *e) {
  LV_UNUSED(e);
  uiInfoRefresh();
  uiToast("已刷新");
}

static void diagCb(lv_event_t *e) {
  LV_UNUSED(e);
  uiWifiShowDiagnostics(uiInfo.group);
}

void uiInfoCreate() {
  uiInfo.scr = uiScreenCreate();
  uiInfo.group = lv_group_create();
  lv_group_set_wrap(uiInfo.group, true);
  uiInfo.onShow = uiInfoRefresh;

  uiTopBar(&uiInfo, "系统", &uiHome);
  lv_obj_t *content = uiContent(uiInfo.scr, true);
  lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_bottom(content, UI_SP_L, 0);
  lv_obj_set_style_pad_row(content, UI_SP_XS, 0);

  uiInfo.first = uiRow(content, uiInfo.group, "刷新数据", NULL, refreshCb, NULL);
  uiRow(content, uiInfo.group, "网络诊断", NULL, diagCb, NULL);

  uiInfoRow(content, uiInfo.group, "芯片", &s_vChip);
  uiInfoRow(content, uiInfo.group, "内核", &s_vCores);
  uiInfoRow(content, uiInfo.group, "主频", &s_vFreq);
  uiInfoRow(content, uiInfo.group, "闪存", &s_vFlash);
  uiInfoRow(content, uiInfo.group, "PSRAM", &s_vPsram);
  uiInfoRow(content, uiInfo.group, "空闲堆", &s_vHeap);
  uiInfoRow(content, uiInfo.group, "运行", &s_vUptime);
  uiInfoRow(content, uiInfo.group, "LVGL", &s_vLvgl);
  uiInfoRow(content, uiInfo.group, "版本", &s_vVersion);

  /* 尾部留白，焦点落到最后一行时焦点环不被内容区裁切 */
  lv_obj_t *sp = lv_obj_create(content);
  lv_obj_remove_style_all(sp);
  lv_obj_set_size(sp, LV_PCT(100), UI_SP_L);
  lv_obj_clear_flag(sp, LV_OBJ_FLAG_CLICKABLE);

  uiInfoRefresh();
}
