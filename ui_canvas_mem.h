#pragma once
#include <Arduino.h>

/* 三个游戏页（贪吃蛇 / 打砖块 / 像素鸟）共用一块 112x88 TRUE_COLOR 画布缓冲。
 *
 * 三块独立静态缓冲要占 3 x 19.7KB ≈ 59KB 的 .bss，直接把 dram0_0_seg 撑爆。
 * 而游戏页只能从主页进出，同一时刻只会有一个游戏页在渲染，
 * 所以共享一块缓冲是安全的：进入哪个游戏，哪个游戏就整屏重绘一次。
 * 共享后静态占用降到 19.7KB，省出约 39KB。 */
uint16_t *uiGameCanvasBuf();
