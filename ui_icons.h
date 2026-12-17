#pragma once

#include <lvgl.h>

/* 纯代码绘制的矢量图标：lv_canvas + 矩形/圆弧/直线图元，
 * 不依赖图标字体，也不占 flash 位图资源。
 *
 * 画布底色由调用方传入（传图标所在容器的实际背景色），
 * 这样图标方块的四角与背景完全融合，不会出现白底方块。 */
typedef enum {
  UI_ICON_SUN = 0,   /* 背光 */
  UI_ICON_WIFI,
  UI_ICON_CLOCK,
  UI_ICON_STOPWATCH,
  UI_ICON_CHIP,      /* 系统 */
  UI_ICON_GEAR,      /* 设置 */
  UI_ICON_SNAKE,     /* 贪吃蛇 */
  UI_ICON_DICE,      /* 随机数 */
  UI_ICON_UPGRADE,   /* 在线更新 */
  UI_ICON_WEATHER,   /* 天气 */
  UI_ICON_BRICK,     /* 打砖块 */
  UI_ICON_BIRD       /* 像素鸟 */
} UiIconId;

/* 返回 24x24 画布对象；color 为线条/填充色，bgColor 为画布底色。
 * bgColor 必须是 lv_color_t（不要传 lv_color_t.full 的 16bit 原始值，
 * 它会被当成 24bit RGB 解析成完全不同的颜色）。
 * 画布缓冲区是静态的，最多同时存在 13 个图标实例。 */
lv_obj_t *uiIconCreate(lv_obj_t *parent, UiIconId id, uint32_t color, lv_color_t bgColor);

/* 顶栏用的三段弧 WiFi 指示器（单实例，自带静态缓冲区）。
 * level 1~3 依次点亮从内到外的三段弧，0 表示未联网。 */
lv_obj_t *uiWifiIconCreate(lv_obj_t *parent, lv_color_t bgColor);
void uiWifiIconSetLevel(int level, uint32_t color);
