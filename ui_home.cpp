#include "ui_common.h"
#include "ui_icons.h"
#include "ui_art.h"
#include "input.h"
#include "net.h"
#include "settings.h"

UiScreen uiHome = {NULL, NULL, NULL, NULL};
lv_obj_t *uiSplash = NULL;

static lv_obj_t *s_time = NULL;
static lv_obj_t *s_date = NULL;
static lv_obj_t *s_tiles[12];
static uint8_t s_tileCount = 0;

static void tileClicked(lv_event_t *e) {
  UiScreen *target = (UiScreen *)lv_event_get_user_data(e);
  if (target) uiNav(target, LV_SCR_LOAD_ANIM_MOVE_LEFT);
}

/* 主页九宫格的二维导航：dx/dy 在行列之间移动并环绕。
 * 默认的编码器焦点移动是一维顺序，用在 3x3 宫格上“上/下”会走错格，
 * 所以主页注册自己的方向导航；离开主页时由 uiNav 统一清空回调。 */
static void homeNav(int8_t dx, int8_t dy) {
  if (s_tileCount == 0) return;

  int cur = 0;
  lv_obj_t *f = lv_group_get_focused(uiHome.group);
  for (int i = 0; i < s_tileCount; i++) {
    if (s_tiles[i] == f) { cur = i; break; }
  }

  int col = cur % 3;
  int row = cur / 3;
  col = (col + dx + 3) % 3;
  row = (row + dy + 3) % 3;

  int next = row * 3 + col;
  if (next < s_tileCount) lv_group_focus_obj(s_tiles[next]);
}

static void opacityAnimCb(void *var, int32_t value) {
  lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)value, 0);
}

static void fadeIn(lv_obj_t *obj, uint32_t delay) {
  lv_obj_set_style_opa(obj, LV_OPA_TRANSP, 0);

  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, obj);
  lv_anim_set_exec_cb(&a, opacityAnimCb);
  lv_anim_set_values(&a, 0, 255);
  lv_anim_set_time(&a, 260);
  lv_anim_set_delay(&a, delay);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
}

static lv_obj_t *createTile(lv_obj_t *parent, UiIconId icon, uint32_t color,
                            const char *name, UiScreen *target) {
  lv_obj_t *tile = lv_obj_create(parent);
  lv_obj_remove_style_all(tile);
  lv_obj_set_size(tile, 38, 52);
  /* 白底上的图标格：用功能色做极浅填充 + 同色描边，
   * 比一排纯白卡片更有辨识度，也接近热门 LVGL 设备面板的观感。 */
  lv_obj_set_style_bg_color(tile, lv_color_hex(color), 0);
  lv_obj_set_style_bg_opa(tile, LV_OPA_10, 0);
  lv_obj_set_style_radius(tile, 10, 0);
  lv_obj_set_style_border_width(tile, 1, 0);
  lv_obj_set_style_border_color(tile, lv_color_hex(color), 0);
  lv_obj_set_style_border_opa(tile, LV_OPA_30, 0);
  /* 按下只加深描边、不改底色：图标画布底色与瓦片底色一致，
   * 底色一变图标方块的四角就会露出来。 */
  lv_obj_set_style_border_opa(tile, LV_OPA_COVER, LV_STATE_PRESSED);
  lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(tile, tileClicked, LV_EVENT_CLICKED, target);
  uiFocusable(tile, uiHome.group);

  /* 图标是 lv_canvas 现场绘制的，不依赖图标字体。
   * 画布不透明，所以底色取“功能色 10% 叠在白底上”的实际颜色，
   * 与瓦片底色完全一致，方块边界自然隐形。 */
  lv_color_t bg = lv_color_mix(lv_color_hex(color), lv_color_hex(COL_BG), LV_OPA_10);
  lv_obj_t *ic = uiIconCreate(tile, icon, color, bg);
  if (ic) lv_obj_align(ic, LV_ALIGN_TOP_MID, 0, 4);

  lv_obj_t *tx = uiLabel(tile, name, &ui_font_16, COL_TEXT);
  lv_obj_align(tx, LV_ALIGN_BOTTOM_MID, 0, -3);

  return tile;
}

static void uiHomeShow() {
  inputSetNavigationHandler(homeNav);
  uiHomeTick();
  for (uint8_t i = 0; i < s_tileCount; i++) {
    fadeIn(s_tiles[i], i * 35);
  }
}

void uiHomeCreate() {
  uiHome.scr = uiScreenCreate();
  uiHome.group = lv_group_create();
  lv_group_set_wrap(uiHome.group, true);
  uiHome.onShow = uiHomeShow;

  s_time = uiLabel(uiHome.scr, "--:--", &lv_font_montserrat_16, COL_TEXT);
  lv_obj_set_pos(s_time, 6, 1);

  /* 顶栏只保留三段弧的 WiFi 指示器（代码绘制），
   * 弧的点亮段数与颜色直接反映信号强度，不再另画信号柱。 */
  lv_obj_t *wifi = uiWifiIconCreate(uiHome.scr, lv_color_hex(COL_BG));
  lv_obj_align(wifi, LV_ALIGN_TOP_RIGHT, -4, 2);

  lv_obj_t *hi = uiAccentLabel(uiHome.scr, "你好", &ui_font_16);
  lv_obj_set_pos(hi, 6, 25);

  s_date = uiLabel(uiHome.scr, "等待同步", &ui_font_16, COL_MUTED);
  lv_obj_align(s_date, LV_ALIGN_TOP_RIGHT, -6, 25);

  lv_obj_t *grid = lv_obj_create(uiHome.scr);
  lv_obj_remove_style_all(grid);
  lv_obj_set_size(grid, 124, 110);
  lv_obj_align(grid, LV_ALIGN_TOP_MID, 0, 47);
  lv_obj_set_style_bg_opa(grid, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_all(grid, 0, 0);
  lv_obj_set_style_pad_column(grid, 5, 0);
  lv_obj_set_style_pad_row(grid, 6, 0);
  lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_flex_align(grid, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  /* 九宫格需要纵向滚动：第三行在可视区外，焦点落到下行时
   * LVGL 的 SCROLL_ON_FOCUS 会自动把对应行滚进来 */
  lv_obj_set_scroll_dir(grid, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(grid, LV_SCROLLBAR_MODE_OFF);

  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_SUN, 0xD97706, "背光", &uiBright);
  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_WIFI, 0x2563EB, "网络", &uiWifi);
  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_WEATHER, 0x0284C7, "天气", &uiWeather);
  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_CLOCK, 0x7C3AED, "时钟", &uiClock);
  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_STOPWATCH, 0x059669, "秒表", &uiStopwatch);
  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_DICE, 0xEA580C, "骰子", &uiDice);
  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_SNAKE, 0x65A30D, "贪吃", &uiGame);
  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_BRICK, 0xDB2777, "砖块", &uiBrick);
  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_BIRD, 0xF59E0B, "小鸟", &uiFlappy);
  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_CHIP, 0x0891B2, "系统", &uiInfo);
  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_UPGRADE, 0x0D9488, "更新", &uiOta);
  s_tiles[s_tileCount++] = createTile(grid, UI_ICON_GEAR, 0x64748B, "设置", &uiSettings);

  uiHome.first = s_tiles[0];
}

void uiHomeTick() {
  if (!s_time) return;

  struct tm t;
  char buf[24];

  if (netGetTime(&t)) {
    snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
    lv_label_set_text(s_time, buf);
    snprintf(buf, sizeof(buf), "%d月%d日", t.tm_mon + 1, t.tm_mday);
    lv_label_set_text(s_date, buf);
  } else {
    lv_label_set_text(s_time, "--:--");
    if (netApActive()) {
      lv_label_set_text(s_date, "配网模式");
    } else if (netHasCreds()) {
      lv_label_set_text(s_date, "等待同步");
    } else {
      lv_label_set_text(s_date, "未配置网络");
    }
  }

  uint32_t color = COL_MUTED;
  int level = 0;

  if (netApActive()) {
    color = COL_WARN;
    level = 3;                 /* 配网热点广播中，给满三段 */
  } else if (netConnected()) {
    int rssi = netRSSI();
    color = (rssi > -72) ? COL_OK : COL_WARN;
    level = (rssi >= -60) ? 3 : (rssi >= -70) ? 2 : 1;
  }

  uiWifiIconSetLevel(level, color);
}

void uiSplashCreate() {
  uiSplash = uiScreenCreate();

  /* 代码绘制的太空人插画，替代原来的大号文字 LOGO */
  lv_obj_t *astro = uiArtAstronautCreate(uiSplash, lv_color_hex(COL_BG));
  lv_obj_align(astro, LV_ALIGN_TOP_MID, 0, 16);

  lv_obj_t *sub = uiLabel(uiSplash, "ESP32-S3", &lv_font_montserrat_16, COL_TEXT);
  lv_obj_align(sub, LV_ALIGN_TOP_MID, 0, 78);

  lv_obj_t *cn = uiLabel(uiSplash, "智能控制", &ui_font_16, COL_MUTED);
  lv_obj_align(cn, LV_ALIGN_TOP_MID, 0, 100);

  lv_obj_t *sp = lv_spinner_create(uiSplash, 700, 60);
  lv_obj_set_size(sp, 22, 22);
  lv_obj_align(sp, LV_ALIGN_BOTTOM_MID, 0, -12);
  lv_obj_set_style_arc_width(sp, 2, LV_PART_MAIN);
  lv_obj_set_style_arc_color(sp, lv_color_hex(COL_LINE), LV_PART_MAIN);
  lv_obj_set_style_arc_width(sp, 2, LV_PART_INDICATOR);
  lv_obj_add_style(sp, uiStyleAccentArc(), LV_PART_INDICATOR);
  lv_obj_clear_flag(sp, LV_OBJ_FLAG_CLICKABLE);
}
