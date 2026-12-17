/*
 * ESP32-S3 + ST7735S 1.8" (128x160) + LVGL 8.3
 * 旋钮/摇杆控制的类系统 UI
 *
 * 依赖库：
 *   LVGL 8.3.11
 *   TFT_eSPI 2.5.4x
 *
 * 中文字库：
 *   ui_font_16.c 由 Noto Sans SC 16px 生成，已包含界面全部汉字。
 *   LVGL 内置 lv_font_simsun_16_cjk 也在 lv_conf.h 中开启作为后备。
 *
 * 使用前：
 *   1. 把 setup/lv_conf.h 复制到 Arduino/libraries/ 目录（与 lvgl 文件夹同级）
 *   2. 按 setup/User_Setup.h 修改 TFT_eSPI 库的 User_Setup.h
 *   3. Wi-Fi 凭据保存在 NVS：首次上电进入配网热点，用手机网页或设备端输入法配网
 */

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <lvgl.h>

#include "config.h"
#include "backlight.h"
#include "input.h"
#include "net.h"
#include "settings.h"
#include "ui_common.h"
#include "ui_provision.h"
#include "web.h"
#include "weather.h"

TFT_eSPI tft = TFT_eSPI();

static lv_disp_draw_buf_t s_drawBuf;
static lv_disp_drv_t s_dispDrv;
static lv_color_t s_buf1[128 * 40] __attribute__((aligned(4)));
static lv_color_t s_buf2[128 * 40] __attribute__((aligned(4)));

static void dispFlush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *colorP) {
  uint32_t w = area->x2 - area->x1 + 1;
  uint32_t h = area->y2 - area->y1 + 1;

  if (w == 0 || h == 0) {
    lv_disp_flush_ready(drv);
    return;
  }

  // 防御：LVGL 绘制缓冲只有 128*40，异常区域会越界读取并导致花屏
  if (w * h > 128 * 40) {
    Serial.printf("dispFlush overflow: %ux%u\n", (unsigned)w, (unsigned)h);
    lv_disp_flush_ready(drv);
    return;
  }

  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, w, h);
  tft.pushColors((uint16_t *)colorP, w * h, true);
  tft.endWrite();

  lv_disp_flush_ready(drv);
}

static void splashDoneCb(lv_timer_t *t) {
  lv_timer_del(t);
  /* AP 配网模式先进入配网引导页，其余情况进主页 */
  if (netApActive()) {
    uiNav(&uiProvision, LV_SCR_LOAD_ANIM_FADE_ON);
  } else {
    uiNav(&uiHome, LV_SCR_LOAD_ANIM_FADE_ON);
  }
}

void setup() {
  Serial.begin(115200);

  // 先关背光，避免上电白屏
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, LOW);

  tft.init();
  tft.setRotation(0);

  // 启动时打印实际生效的显示/内存配置，避免 IDE 加载到旧库或缓存
#ifdef USE_HSPI_PORT
  const char *tftBus = "HSPI";
#else
  const char *tftBus = "FSPI";
#endif
#if defined(ST7735_REDTAB)
  const char *tftTab = "REDTAB";
#elif defined(ST7735_GREENTAB2)
  const char *tftTab = "GREENTAB2";
#elif defined(ST7735_GREENTAB)
  const char *tftTab = "GREENTAB";
#elif defined(ST7735_BLACKTAB)
  const char *tftTab = "BLACKTAB";
#else
  const char *tftTab = "UNKNOWN";
#endif
  Serial.printf("TFT CFG: %s %s %dx%d SPI=%dMHz\n",
                tftBus, tftTab, tft.width(), tft.height(), SPI_FREQUENCY / 1000000);
  Serial.printf("LVGL: depth=%d swap=%d mem=%uKB DIAG_NET=%d\n",
                LV_COLOR_DEPTH, LV_COLOR_16_SWAP,
                (unsigned)(LV_MEM_SIZE / 1024), DIAG_DISABLE_NET);

  tft.fillScreen(TFT_BLACK);

  lv_init();

  lv_disp_draw_buf_init(&s_drawBuf, s_buf1, s_buf2, 128 * 40);

  lv_disp_drv_init(&s_dispDrv);
  s_dispDrv.hor_res = 128;
  s_dispDrv.ver_res = 160;
  s_dispDrv.flush_cb = dispFlush;
  s_dispDrv.draw_buf = &s_drawBuf;
  lv_disp_drv_register(&s_dispDrv);

  inputInit();
  inputCreate();

  cfgLoad();
  blBegin();

#if !DIAG_DISABLE_NET
  netBegin();
  webBegin();
  weatherBegin();
#endif

  uiInit();

  lv_scr_load(uiSplash);

  blFadeTo(g_cfg.brightness, 700);
  inputResetActivity();

  lv_timer_create(splashDoneCb, 1600, NULL);
}

void loop() {
  lv_timer_handler();

#if !DIAG_DISABLE_NET
  netLoop();
  webLoop();
  weatherLoop();
#endif

  autoDimTick();

  // 每 10 秒输出一次内存诊断；若花屏前后 LVGL 使用率接近 100%，需要加大 LV_MEM_SIZE
  static uint32_t lastDiag = 0;
  if (millis() - lastDiag > 10000) {
    lastDiag = millis();
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    Serial.printf("DIAG heap=%u lvgl=%u%% frag=%u%%\n",
                  (unsigned)ESP.getFreeHeap(),
                  (unsigned)mon.used_pct,
                  (unsigned)mon.frag_pct);
  }

  delay(5);
}
