#include "backlight.h"
#include "config.h"
#include <lvgl.h>

#if __has_include(<esp_arduino_version.h>)
#include <esp_arduino_version.h>
#endif

#if !defined(ESP_ARDUINO_VERSION_MAJOR) || (ESP_ARDUINO_VERSION_MAJOR < 3)
#define BL_USE_LEGACY_LEDC 1
#else
#define BL_USE_LEGACY_LEDC 0
#endif

static uint8_t s_percent = 0;
static int32_t s_animVal = 0;

void blSetPercent(uint8_t percent) {
  if (percent > 100) percent = 100;
  s_percent = percent;

  uint32_t maxDuty = (1u << BL_PWM_RES) - 1;
  uint32_t duty = (uint32_t)percent * maxDuty / 100;

#if BL_USE_LEGACY_LEDC
  ledcWrite(0, duty);
#else
  ledcWrite(PIN_TFT_BL, duty);
#endif
}

uint8_t blGetPercent() {
  return s_percent;
}

static void blAnimCb(void *var, int32_t value) {
  LV_UNUSED(var);
  blSetPercent((uint8_t)value);
}

void blFadeTo(uint8_t percent, uint16_t ms) {
  if (percent > 100) percent = 100;

  lv_anim_del(&s_animVal, blAnimCb);

  if (ms == 0) {
    blSetPercent(percent);
    return;
  }

  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, &s_animVal);
  lv_anim_set_exec_cb(&a, blAnimCb);
  lv_anim_set_values(&a, s_percent, percent);
  lv_anim_set_time(&a, ms);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
}

void blBegin() {
  pinMode(PIN_TFT_BL, OUTPUT);
#if BL_USE_LEGACY_LEDC
  ledcSetup(0, BL_PWM_FREQ, BL_PWM_RES);
  ledcAttachPin(PIN_TFT_BL, 0);
#else
  ledcAttach(PIN_TFT_BL, BL_PWM_FREQ, BL_PWM_RES);
#endif
  blSetPercent(0);
}
