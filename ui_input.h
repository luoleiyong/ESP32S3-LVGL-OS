#pragma once
#include <lvgl.h>

typedef void (*UiInputDoneCb)(const char *text, void *userData);

// 设备端紧凑输入法：字母 / 数字 / 常用符号，摇杆移动焦点、按下输入
void uiInputOpen(const char *title, const char *initial, uint8_t maxLen,
                 bool password, lv_group_t *parentGroup,
                 UiInputDoneCb cb, void *userData);

bool uiInputIsOpen();
