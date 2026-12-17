#pragma once

#include <lvgl.h>

/* 代码绘制的太空人插画（56x56 画布，单实例静态缓冲）。
 * 白色宇航服画在浅蓝圆形“太空”底上，保证在白底页面上也有足够对比度。
 * bgColor 传所在页面的背景色（lv_color_t），画布四角与页面融合。 */
lv_obj_t *uiArtAstronautCreate(lv_obj_t *parent, lv_color_t bgColor);
