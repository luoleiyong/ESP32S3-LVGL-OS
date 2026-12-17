#pragma once
#include <Arduino.h>

/* 多日天气预报（Open-Meteo，免费无 Key）。
 * 后台任务先用 IP 定位拿到当前城市经纬度，再拉取预报；
 * UI 只读缓存，永不阻塞 LVGL。 */

#define WEATHER_DAYS 5

struct WeatherDay {
  int8_t code;   /* WMO 天气代码 */
  int8_t tmax;
  int8_t tmin;
};

void weatherBegin();
void weatherLoop();       /* 主循环调用：到期自动刷新 */
void weatherRequest();    /* 立即刷新（页面上的“刷新”按钮） */

/* 丢弃已定位的经纬度，下次刷新重新做 IP 定位 */
void weatherRelocate();
/* 当前城市名：定位成功前返回 config.h 里的 WEATHER_CITY 兜底值 */
const char *weatherCity();
/* 是否已经定位成功 */
bool weatherGeoDone();

bool weatherBusy();
bool weatherValid();
int  weatherCount();
const WeatherDay *weatherDay(int index);

/* WMO 代码 -> 中文短名（晴/多云/阴/雾/雨/雪/雷雨） */
const char *weatherDesc(int8_t code);
/* WMO 代码 -> 图标类型：0 晴 1 云 2 雨 3 雪 */
int weatherIcon(int8_t code);
