#pragma once
#include <lvgl.h>

void inputInit();
lv_indev_t *inputCreate();
void inputRead(lv_indev_drv_t *drv, lv_indev_data_t *data);
void inputSetGroup(lv_group_t *group);
void inputActivity();
void inputResetActivity();
void autoDimTick();

// 摇杆方向感知导航：注册后摇杆左右/上下不再产生 enc_diff，而是回调 dx/dy
// dx: -1 左 / 1 右；dy: -1 上 / 1 下；回调在 LVGL 定时器（indev read）上下文执行
void inputSetNavigationHandler(void (*cb)(int8_t dx, int8_t dy));
void inputClearNavigationHandler();

// 游戏用：直接读摇杆当前方向（-1/0/1），不经过重复节流，可用于连续控制。
// 编码器模式下恒返回 0。
int8_t inputJoyX();
int8_t inputJoyY();
