#pragma once
#include <Arduino.h>

struct UiSettings {
  uint8_t brightness;   // 5..100
  uint8_t theme;        // 0..3
  uint8_t timeoutIdx;   // 息屏时间索引
};

extern UiSettings g_cfg;
extern const uint16_t kTimeoutSec[4];
extern volatile bool g_brightnessDirty;

void cfgLoad();
void cfgSave();
void cfgSaveBrightness();

bool cfgWifiLoad(char *ssid, size_t ssidSize, char *pass, size_t passSize);
bool cfgWifiSave(const char *ssid, const char *pass);
void cfgWifiClear();
