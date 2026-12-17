#pragma once

#include <Arduino.h>
#include <lvgl.h>
#include "config.h"

/* ---------------- 配色（白底浅色主题） ----------------
 * 白底 + 中性灰描边 + 强调色。文字/图标必须用 COL_TEXT / COL_MUTED，
 * 不要在白底上用浅色（0x34D399 这类）做前景，对比度会不够。
 */
#define COL_BG        0xFFFFFF   /* 页面底色 */
#define COL_BG_DARK   0xF2F4F7   /* 次级底色 */
#define COL_SURFACE   0xFFFFFF   /* 卡片 */
#define COL_SURFACE2  0xF1F3F6   /* 按钮 / 行内浅底 */
#define COL_LINE      0xE3E7EC   /* 描边 / 分隔线 */
#define COL_TEXT      0x151A20   /* 主文字 */
#define COL_MUTED     0x6E7781   /* 次文字 */
#define COL_OK        0x15803D
#define COL_WARN      0xB45309
#define COL_ERR       0xB91C1C
/* 深色遮罩与深色提示条：白底弹层必须用深遮罩，否则层次糊在一起 */
#define COL_SCRIM     0x0F1419
#define COL_TOAST     0x262D35
#define COL_ON_DARK   0xFFFFFF

LV_FONT_DECLARE(ui_font_16)
/* 修改界面中文文案后，用 lv_font_conv 按 setup/font_symbols.txt 重新生成 ui_font_16.c */

/* ---------------- 设计令牌 ----------------
 * 128x160 小屏统一取值，新增组件必须引用这里的令牌，避免各页面数值漂移。
 */
/* 间距 */
#define UI_SP_XS     2
#define UI_SP_S      4
#define UI_SP_M      6
#define UI_SP_L      8
#define UI_SP_XL     12
/* 圆角 */
#define UI_R_S       4
#define UI_R_M       8
#define UI_R_L       10
#define UI_R_XL      12
/* 动画时长（ms） */
#define UI_ANIM_FAST 150
#define UI_ANIM_MID  200
#define UI_ANIM_SLOW 260
/* 字体 */
#define UI_FONT_BODY   (&ui_font_16)          /* 中文 + ASCII 正文 */
#define UI_FONT_NUM    (&lv_font_montserrat_14) /* 纯 ASCII 数值（IP/MAC/RSSI） */
#define UI_FONT_ICON   (&lv_font_montserrat_16) /* LV_SYMBOL_* 图标 */
#define UI_FONT_ICON_L (&lv_font_montserrat_24)
#define UI_FONT_LOGO   (&lv_font_montserrat_36)
/* 布局 */
#define UI_TOP_H      24
#define UI_ROW_H      22
#define UI_ROW_H_S    20
#define UI_BTN_H      22
#define UI_DLG_W      116

struct UiScreen {
  lv_obj_t *scr;
  lv_group_t *group;
  lv_obj_t *first;
  void (*onShow)();
};

extern UiScreen uiHome;
extern UiScreen uiBright;
extern UiScreen uiWifi;
extern UiScreen uiScan;
extern UiScreen uiClock;
extern UiScreen uiStopwatch;
extern UiScreen uiSettings;
extern UiScreen uiInfo;
extern UiScreen uiGame;
extern UiScreen uiDice;
extern UiScreen uiOta;
extern UiScreen uiWeather;
extern UiScreen uiBrick;
extern UiScreen uiFlappy;
extern UiScreen uiProvision;
extern lv_obj_t *uiSplash;

void uiInit();
void uiNav(UiScreen *target, lv_scr_load_anim_t anim);
void uiGoHome();
void uiToast(const char *text);
void uiSetAccent(uint8_t index);
uint32_t uiAccentColor();
uint32_t uiAccentTextColor();   /* 白底上当文字色用的深色强调色 */
lv_style_t *uiStyleAccentBg();
lv_style_t *uiStyleAccentText();
lv_style_t *uiStyleAccentArc();

/* ---------------- 通用组件 ---------------- */
lv_obj_t *uiScreenCreate();
lv_obj_t *uiContent(lv_obj_t *scr, bool scrollY);
lv_obj_t *uiTopBar(UiScreen *ctx, const char *title, UiScreen *backTo);
lv_obj_t *uiCard(lv_obj_t *parent, int w, int h);
lv_obj_t *uiLabel(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color);
lv_obj_t *uiAccentLabel(lv_obj_t *parent, const char *text, const lv_font_t *font);
lv_obj_t *uiButton(lv_obj_t *parent, lv_group_t *group, const char *text,
                   int w, int h, lv_event_cb_t cb, void *userData);
lv_obj_t *uiRow(lv_obj_t *parent, lv_group_t *group, const char *left, const char *right,
                lv_event_cb_t cb, void *userData);
lv_obj_t *uiInfoRow(lv_obj_t *parent, lv_group_t *group, const char *key, lv_obj_t **valueOut);
void uiFocusable(lv_obj_t *obj, lv_group_t *group);
void uiRowFocusable(lv_obj_t *obj, lv_group_t *group);

/* ---------------- 可复用弹层 ----------------
 * 统一在 lv_layer_top() 上创建遮罩 + 卡片，独立 group；关闭时恢复父 group 与焦点。
 * 按钮/菜单项回调不会在事件回调里直接删除对象，而是 lv_async_call 延后执行，
 * 因此回调中可以安全地再打开下一个弹层。
 */
typedef void (*UiDialogActionCb)(void *userData);
typedef void (*UiMenuActionCb)(uint8_t index, void *userData);

/* 1~2 个按钮的对话框 */
void uiDialogOpen(const char *title, const char *body,
                  const char *btn1, UiDialogActionCb cb1, void *ud1,
                  const char *btn2, UiDialogActionCb cb2, void *ud2,
                  lv_group_t *parentGroup);
/* 竖排菜单（网络操作等） */
void uiMenuOpen(const char *title, const char *const *items, uint8_t count,
                UiMenuActionCb cb, void *userData, lv_group_t *parentGroup);
/* 键值信息面板（网络诊断），内容可滚动，行焦点自动滚动到可视区 */
void uiDialogOpenInfo(const char *title, const char *const *keys,
                      const char *const *values, uint8_t count,
                      lv_group_t *parentGroup);
bool uiOverlayIsOpen();
void uiOverlayClose();

/* ---------------- 各页面 ---------------- */
void uiHomeCreate();
void uiBrightCreate();
void uiWifiCreate();
void uiClockCreate();
void uiStopwatchCreate();
void uiSettingsCreate();
void uiInfoCreate();
void uiGameCreate();
void uiDiceCreate();
void uiOtaCreate();
void uiWeatherCreate();
void uiBrickCreate();
void uiFlappyCreate();
void uiProvisionCreate();
void uiSplashCreate();

void uiProvisionRefresh();

void uiHomeTick();
void uiBrightRefresh();
void uiWifiRefresh();
void uiClockTick();
void uiSettingsRefresh();
void uiInfoRefresh();
void uiScanPopulate();

/* 网络诊断弹层（网络页 / 系统页共用） */
void uiWifiShowDiagnostics(lv_group_t *parentGroup);
