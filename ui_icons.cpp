#include "ui_icons.h"

#define ICON_PX   24
#define ICON_MAX  13

/* 24x24 true-color 画布：每个 1152 字节，13 个共约 15KB，
 * 只在开机建页时绘制一次，之后不再重绘。 */
LV_ATTRIBUTE_MEM_ALIGN static uint16_t s_buf[ICON_MAX][ICON_PX * ICON_PX];
static uint8_t s_used = 0;

/* ---------------- 图元小工具 ---------------- */

static void fillCircle(lv_obj_t *cv, int cx, int cy, int r, lv_color_t c) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = c;
  d.bg_opa = LV_OPA_COVER;
  d.radius = r;
  lv_canvas_draw_rect(cv, cx - r, cy - r, r * 2, r * 2, &d);
}

static void ring(lv_obj_t *cv, int cx, int cy, int r, int w, lv_color_t c) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_opa = LV_OPA_TRANSP;
  d.border_width = w;
  d.border_color = c;
  d.border_opa = LV_OPA_COVER;
  d.radius = r;
  lv_canvas_draw_rect(cv, cx - r, cy - r, r * 2, r * 2, &d);
}

static void line(lv_obj_t *cv, lv_point_t *pts, uint32_t cnt, int w, lv_color_t c) {
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = c;
  d.width = w;
  d.opa = LV_OPA_COVER;
  /* LVGL 8.3 的线描述符用 round_start / round_end，没有 rounded 字段 */
  d.round_start = 1;
  d.round_end = 1;
  lv_canvas_draw_line(cv, pts, cnt, &d);
}

static void seg(lv_obj_t *cv, int x1, int y1, int x2, int y2, int w, lv_color_t c) {
  lv_point_t p[2] = {{(lv_coord_t)x1, (lv_coord_t)y1}, {(lv_coord_t)x2, (lv_coord_t)y2}};
  line(cv, p, 2, w, c);
}

static void arcSeg(lv_obj_t *cv, int cx, int cy, int r, int a1, int a2, int w, lv_color_t c) {
  lv_draw_arc_dsc_t d;
  lv_draw_arc_dsc_init(&d);
  d.color = c;
  d.width = w;
  d.rounded = 1;
  lv_canvas_draw_arc(cv, cx, cy, r, a1, a2, &d);
}

/* 8 个方向的单位向量，供太阳光芒 / 齿轮齿使用 */
static const int8_t kDirs[8][2] = {
  {1, 0}, {-1, 0}, {0, 1}, {0, -1},
  {1, 1}, {-1, -1}, {1, -1}, {-1, 1}
};

/* 用指定颜色铺满画布缓冲：图元是叠加绘制的，先铺底色再画线，
 * 边缘抗锯齿像素就会朝着底色过渡，而不是朝白色过渡。
 * 注意：底色直接取 lv_color_t，不要经过 lv_color_hex() 二次转换，
 * 否则 16bit 原始值会被当成 24bit RGB，画出整片绿色。 */
static void fillBuf(uint16_t *buf, int n, lv_color_t c) {
  for (int i = 0; i < n; i++) buf[i] = c.full;
}

/* ---------------- 各图标 ---------------- */

static void drawSun(lv_obj_t *cv, lv_color_t c) {
  fillCircle(cv, 12, 12, 4, c);
  for (int i = 0; i < 8; i++) {
    int dx = kDirs[i][0];
    int dy = kDirs[i][1];
    /* 对角方向乘 0.7 近似，让 8 根光芒看起来等长 */
    int ri = (dx && dy) ? 4 : 6;
    int ro = (dx && dy) ? 6 : 9;
    seg(cv, 12 + dx * ri, 12 + dy * ri, 12 + dx * ro, 12 + dy * ro, 2, c);
  }
}

static void drawWifi(lv_obj_t *cv, lv_color_t c) {
  /* 上方三段同心圆弧 + 底部圆点 */
  arcSeg(cv, 12, 12, 10, 225, 315, 2, c);
  arcSeg(cv, 12, 12, 7, 225, 315, 2, c);
  arcSeg(cv, 12, 12, 4, 225, 315, 2, c);
  fillCircle(cv, 12, 17, 2, c);
}

static void drawClock(lv_obj_t *cv, lv_color_t c) {
  ring(cv, 12, 12, 8, 2, c);
  seg(cv, 12, 12, 12, 7, 2, c);   /* 时针朝 12 点 */
  seg(cv, 12, 12, 16, 12, 2, c);  /* 分针朝 3 点 */
  fillCircle(cv, 12, 12, 1, c);
}

static void drawStopwatch(lv_obj_t *cv, lv_color_t c) {
  ring(cv, 12, 13, 7, 2, c);
  /* 顶部按钮与连杆 */
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = c;
  d.bg_opa = LV_OPA_COVER;
  d.radius = 1;
  lv_canvas_draw_rect(cv, 10, 2, 4, 3, &d);
  seg(cv, 12, 5, 12, 6, 2, c);
  /* 指针 */
  seg(cv, 12, 13, 12, 9, 2, c);
}

static void drawChip(lv_obj_t *cv, lv_color_t c) {
  ring(cv, 12, 12, 7, 2, c);
  /* 四边各 3 根引脚 */
  for (int i = 0; i < 3; i++) {
    int p = 8 + i * 4;
    seg(cv, 5, p, 2, p, 1, c);
    seg(cv, 19, p, 22, p, 1, c);
    seg(cv, p, 5, p, 2, 1, c);
    seg(cv, p, 19, p, 22, 1, c);
  }
  fillCircle(cv, 12, 12, 2, c);
}

static void drawGear(lv_obj_t *cv, lv_color_t c, lv_color_t bg) {
  /* 先画齿，再压上环体，最后用底色挖出中心孔 */
  for (int i = 0; i < 8; i++) {
    int dx = kDirs[i][0];
    int dy = kDirs[i][1];
    seg(cv, 12 + dx * 5, 12 + dy * 5, 12 + dx * 9, 12 + dy * 9, 3, c);
  }
  ring(cv, 12, 12, 6, 3, c);
  fillCircle(cv, 12, 12, 2, bg);
}

/* 贪吃蛇：一条圆头折线身体 + 头部圆点与底色眼睛 */
static void drawSnake(lv_obj_t *cv, lv_color_t c, lv_color_t bg) {
  lv_point_t pts[4] = {{4, 18}, {4, 8}, {13, 8}, {13, 14}};
  line(cv, pts, 4, 4, c);
  seg(cv, 13, 14, 18, 14, 4, c);
  fillCircle(cv, 20, 14, 3, c);
  fillCircle(cv, 21, 13, 1, bg);
}

/* 随机数：圆角骰子 + 五点 */
static void drawDice(lv_obj_t *cv, lv_color_t c) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_opa = LV_OPA_TRANSP;
  d.border_width = 2;
  d.border_color = c;
  d.border_opa = LV_OPA_COVER;
  d.radius = 5;
  lv_canvas_draw_rect(cv, 4, 4, 16, 16, &d);
  fillCircle(cv, 9, 9, 2, c);
  fillCircle(cv, 15, 9, 2, c);
  fillCircle(cv, 12, 12, 2, c);
  fillCircle(cv, 9, 15, 2, c);
  fillCircle(cv, 15, 15, 2, c);
}

/* 在线更新：向下箭头 + 底部托盘 */
static void drawUpgrade(lv_obj_t *cv, lv_color_t c) {
  seg(cv, 12, 3, 12, 13, 2, c);
  seg(cv, 8, 9, 12, 13, 2, c);
  seg(cv, 16, 9, 12, 13, 2, c);
  seg(cv, 5, 14, 5, 19, 2, c);
  seg(cv, 19, 14, 19, 19, 2, c);
  seg(cv, 5, 20, 19, 20, 2, c);
}

/* 天气：太阳在左上，云在右下压住太阳一角 */
static void drawWeather(lv_obj_t *cv, lv_color_t c, lv_color_t bg) {
  fillCircle(cv, 9, 9, 5, c);
  for (int i = 0; i < 8; i++) {
    int dx = kDirs[i][0];
    int dy = kDirs[i][1];
    int ri = (dx && dy) ? 6 : 7;
    int ro = (dx && dy) ? 8 : 10;
    seg(cv, 9 + dx * ri, 9 + dy * ri, 9 + dx * ro, 9 + dy * ro, 1, c);
  }
  /* 云用底色先挖一块，再压一个略深的外轮廓 */
  fillCircle(cv, 12, 16, 5, bg);
  fillCircle(cv, 17, 17, 4, bg);
  {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c;
    d.bg_opa = LV_OPA_COVER;
    d.radius = 4;
    lv_canvas_draw_rect(cv, 9, 15, 12, 6, &d);
  }
  fillCircle(cv, 13, 15, 3, c);
  fillCircle(cv, 17, 15, 3, c);
}

/* 打砖块：三行砖 + 底部挡板 */
static void drawBrick(lv_obj_t *cv, lv_color_t c) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = c;
  d.bg_opa = LV_OPA_COVER;
  d.radius = 1;
  for (int r = 0; r < 3; r++) {
    for (int i = 0; i < 3; i++) {
      lv_canvas_draw_rect(cv, 3 + i * 6, 4 + r * 4, 5, 3, &d);
    }
  }
  d.radius = 2;
  lv_canvas_draw_rect(cv, 7, 19, 10, 3, &d);
  fillCircle(cv, 12, 15, 2, c);
}

/* 像素鸟：鸟身 + 眼睛 + 尖嘴 */
static void drawBird(lv_obj_t *cv, lv_color_t c, lv_color_t bg) {
  fillCircle(cv, 11, 12, 7, c);
  fillCircle(cv, 14, 9, 3, bg);
  fillCircle(cv, 15, 9, 1, c);
  /* 嘴 */
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = c;
  d.bg_opa = LV_OPA_COVER;
  d.radius = 1;
  lv_canvas_draw_rect(cv, 17, 12, 4, 3, &d);
  /* 翅膀 */
  fillCircle(cv, 8, 14, 3, bg);
  fillCircle(cv, 8, 14, 2, c);
}

/* ---------------- 对外接口 ---------------- */

lv_obj_t *uiIconCreate(lv_obj_t *parent, UiIconId id, uint32_t color, lv_color_t bgColor) {
  if (s_used >= ICON_MAX) return NULL;

  uint16_t *buf = s_buf[s_used];
  fillBuf(buf, ICON_PX * ICON_PX, bgColor);

  lv_obj_t *cv = lv_canvas_create(parent);
  lv_canvas_set_buffer(cv, buf, ICON_PX, ICON_PX, LV_IMG_CF_TRUE_COLOR);
  lv_obj_clear_flag(cv, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(cv, LV_OBJ_FLAG_SCROLLABLE);
  s_used++;

  lv_color_t c = lv_color_hex(color);

  switch (id) {
    case UI_ICON_SUN:       drawSun(cv, c); break;
    case UI_ICON_WIFI:      drawWifi(cv, c); break;
    case UI_ICON_CLOCK:     drawClock(cv, c); break;
    case UI_ICON_STOPWATCH: drawStopwatch(cv, c); break;
    case UI_ICON_CHIP:      drawChip(cv, c); break;
    case UI_ICON_GEAR:      drawGear(cv, c, bgColor); break;
    case UI_ICON_SNAKE:     drawSnake(cv, c, bgColor); break;
    case UI_ICON_DICE:      drawDice(cv, c); break;
    case UI_ICON_UPGRADE:   drawUpgrade(cv, c); break;
    case UI_ICON_WEATHER:   drawWeather(cv, c, bgColor); break;
    case UI_ICON_BRICK:     drawBrick(cv, c); break;
    case UI_ICON_BIRD:      drawBird(cv, c, bgColor); break;
    default: break;
  }
  return cv;
}

/* ---------------- 顶栏 WiFi 指示器（三段弧 + 圆点） ---------------- */

#define WIFI_W 18
#define WIFI_H 16
#define WIFI_CX 9
#define WIFI_CY 12

/* 三段弧的半径：由内到外，正好对应 1~3 格信号 */
static const int8_t kWifiRadii[3] = {4, 7, 10};

LV_ATTRIBUTE_MEM_ALIGN static uint16_t s_wifiBuf[WIFI_W * WIFI_H];
static lv_obj_t *s_wifiCv = NULL;
static lv_color_t s_wifiBg;
static int s_wifiLevel = -1;
static uint32_t s_wifiColor = 0xFFFFFFFF;

lv_obj_t *uiWifiIconCreate(lv_obj_t *parent, lv_color_t bgColor) {
  s_wifiBg = bgColor;
  s_wifiLevel = -1;

  s_wifiCv = lv_canvas_create(parent);
  lv_canvas_set_buffer(s_wifiCv, s_wifiBuf, WIFI_W, WIFI_H, LV_IMG_CF_TRUE_COLOR);
  lv_obj_clear_flag(s_wifiCv, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(s_wifiCv, LV_OBJ_FLAG_SCROLLABLE);

  uiWifiIconSetLevel(0, 0x9AA4AE);
  return s_wifiCv;
}

/* level 1~3 点亮由内到外的第 1~3 段弧；0 表示没连上，
 * 三段弧与圆点全部退成浅灰，形状保持稳定不跳动。 */
void uiWifiIconSetLevel(int level, uint32_t color) {
  if (!s_wifiCv) return;

  if (level < 0) level = 0;
  if (level > 3) level = 3;
  if (level == s_wifiLevel && color == s_wifiColor) return;

  s_wifiLevel = level;
  s_wifiColor = color;

  fillBuf(s_wifiBuf, WIFI_W * WIFI_H, s_wifiBg);

  lv_color_t on = lv_color_hex(color);
  lv_color_t off = lv_color_hex(0xDFE4EA);

  for (int i = 0; i < 3; i++) {
    arcSeg(s_wifiCv, WIFI_CX, WIFI_CY, kWifiRadii[i], 225, 315, 2,
           (i < level) ? on : off);
  }
  fillCircle(s_wifiCv, WIFI_CX, WIFI_CY + 1, 2, (level > 0) ? on : off);

  lv_obj_invalidate(s_wifiCv);
}
