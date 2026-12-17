#pragma once
#include <Arduino.h>

/*======================================================================
 *  ESP32-S3 + ST7735S 1.8" 128x160 + LVGL 8.3  智能旋钮/摇杆 UI
 *  修改接线后，务必同步修改 TFT_eSPI 库里的 User_Setup.h（见 setup 目录）
 *====================================================================*/

// ---------------- TFT 屏幕接线 ----------------
#define PIN_TFT_MOSI 11
#define PIN_TFT_SCLK 12
#define PIN_TFT_CS   10
#define PIN_TFT_DC    9
#define PIN_TFT_RST  14
#define PIN_TFT_BL   21   // 背光，支持 PWM 调光

// ---------------- 输入模块 ----------------
// INPUT_ENCODER : 旋转编码器（EC11），A/B + 按下
// INPUT_JOYSTICK: 五向摇杆模块，X/Y 模拟量 + 按下
#define INPUT_ENCODER  0
#define INPUT_JOYSTICK 1
#ifndef INPUT_TYPE
#define INPUT_TYPE INPUT_JOYSTICK
#endif

#define PIN_IN_A   4   // 编码器 A 相 / 摇杆 X
#define PIN_IN_B   5   // 编码器 B 相 / 摇杆 Y
#define PIN_IN_SW  6   // 编码器/摇杆 按下（低电平有效）
// 若旋转方向与界面焦点移动方向相反，把 PIN_IN_A 与 PIN_IN_B 对调即可
#define ENC_COUNTS_PER_STEP 4   // 编码器每格脉冲数（不跟手时可改成 2）

#define JOY_THRESHOLD  900   // 摇杆偏离中心的 ADC 阈值
#define JOY_REPEAT_MS  260   // 摇杆连续推动的重复间隔

// ---------------- Wi-Fi 配网 / NTP ----------------
// Wi-Fi 凭据保存在 NVS：首次上电自动开热点，网页配网或设备端输入法写入
#define AP_SSID_PREFIX "ESP32-S3-Config"
#define AP_PASSWORD    "12345678"   // 至少 8 位；改成空字符串则为开放热点
#define AP_FALLBACK_MS 20000         // STA 连接失败多久后自动开热点

// 显示问题排查：1 = 完全禁用 Wi-Fi/Web，仅运行显示与 UI
// 当前改回 0，启用 AP/Web 配网；若单独排查显示再临时改 1
#define DIAG_DISABLE_NET 0
#define WIFI_RETRY_MS  12000         // 未连接时重试 STA 的间隔
#define MDNS_HOSTNAME  "lvgl-os"     // STA 连接后 http://lvgl-os.local

#define NTP_SERVER_1 "ntp.aliyun.com"
#define NTP_SERVER_2 "ntp.tencent.com"
#define NTP_SERVER_3 "cn.pool.ntp.org"
#define TZ_OFFSET_SEC (8 * 3600)   // 东八区

// ---------------- 天气（Open-Meteo，免费无需 API Key） ----------------
// 联网后会自动做 IP 定位拿到当前城市，下面的值只作为定位失败时的兜底
#define WEATHER_CITY   "北京"
#define WEATHER_LAT    "39.90"
#define WEATHER_LON    "116.40"
#define WEATHER_TTL_MS (30UL * 60UL * 1000UL)   // 成功缓存 30 分钟
#define WEATHER_RETRY_MS (60UL * 1000UL)        // 失败 1 分钟后重试

// ---------------- UI / 背光 ----------------
#define BL_PWM_FREQ 20000
#define BL_PWM_RES  10
#define UI_ANIM_MS  200

#define APP_VERSION "1.1.0"
