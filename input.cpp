#include "input.h"
#include "config.h"
#include "settings.h"
#include "backlight.h"
#include <Arduino.h>
#include "soc/gpio_reg.h"
#include "soc/soc.h"

static lv_indev_t *s_indev = NULL;
static lv_indev_drv_t s_indevDrv;   // LVGL 只保存指针，必须静态存放
static uint32_t s_lastActivity = 0;
static bool s_dimmed = false;
static bool s_wakeLatch = false;
static void (*s_navCb)(int8_t dx, int8_t dy) = NULL;

#if INPUT_TYPE == INPUT_ENCODER

static volatile int32_t s_encPos = 0;
static volatile uint8_t s_encPrev = 0;
static volatile int8_t s_encAcc = 0;

static const int8_t kEncTable[16] IRAM_ATTR = {
  0, -1, 1, 0,
  1, 0, 0, -1,
  -1, 0, 0, 1,
  0, 1, -1, 0
};

static void IRAM_ATTR encISR() {
  // ISR 里不能调用 digitalRead（可能位于 flash）。直接读 GPIO 输入寄存器。
  uint32_t in = REG_READ(GPIO_IN_REG);
  uint8_t a = (in >> PIN_IN_A) & 1;
  uint8_t b = (in >> PIN_IN_B) & 1;
  uint8_t cur = (a << 1) | b;

  s_encAcc += kEncTable[(s_encPrev << 2) | cur];
  s_encPrev = cur;

  if (s_encAcc >= ENC_COUNTS_PER_STEP) {
    s_encPos++;
    s_encAcc = 0;
  } else if (s_encAcc <= -ENC_COUNTS_PER_STEP) {
    s_encPos--;
    s_encAcc = 0;
  }
}

#else

static int s_joyCx = 2048;
static int s_joyCy = 2048;
static uint32_t s_joyNext = 0;
static int8_t s_joyAxis = 0;   // ±1 = 左右，±2 = 上下
static bool s_joyHeld = false;

static int8_t joyDir(int v, int center) {
  if (v < center - JOY_THRESHOLD) return 1;
  if (v > center + JOY_THRESHOLD) return -1;
  return 0;
}

// 轮询摇杆：输出本帧移动方向（含 JOY_REPEAT_MS 自动重复）
static void joyPoll(int8_t *dx, int8_t *dy) {
  *dx = 0;
  *dy = 0;

  int x = analogRead(PIN_IN_A);
  int y = analogRead(PIN_IN_B);
  int8_t hx = joyDir(x, s_joyCx);
  int8_t vy = joyDir(y, s_joyCy);

  if (!hx && !vy) {
    s_joyHeld = false;
    s_joyAxis = 0;
    return;
  }

  int8_t axis;
  if (hx && vy) {
    // 斜向推动时取偏离更大的一轴，避免一次移动两格
    int ax = x - s_joyCx; if (ax < 0) ax = -ax;
    int ay = y - s_joyCy; if (ay < 0) ay = -ay;
    axis = (ax >= ay) ? hx : (int8_t)(vy * 2);
  } else if (hx) {
    axis = hx;
  } else {
    axis = (int8_t)(vy * 2);
  }

  uint32_t now = millis();
  bool emit = false;

  if (!s_joyHeld || axis != s_joyAxis) {
    s_joyHeld = true;
    s_joyAxis = axis;
    s_joyNext = now + JOY_REPEAT_MS;
    emit = true;
  } else if ((int32_t)(now - s_joyNext) >= 0) {
    s_joyNext = now + JOY_REPEAT_MS;
    emit = true;
  }

  if (!emit) return;

  if (axis == 1) *dx = 1;
  else if (axis == -1) *dx = -1;
  else if (axis == 2) *dy = 1;
  else if (axis == -2) *dy = -1;
}

#endif

static bool readButton() {
  static bool pressed = false;
  static uint32_t lastChange = 0;

  bool raw = (digitalRead(PIN_IN_SW) == LOW);
  uint32_t now = millis();

  if (raw != pressed && (now - lastChange) > 12) {
    pressed = raw;
    lastChange = now;
  }
  return pressed;
}

void inputInit() {
  pinMode(PIN_IN_SW, INPUT_PULLUP);

#if INPUT_TYPE == INPUT_ENCODER
  pinMode(PIN_IN_A, INPUT_PULLUP);
  pinMode(PIN_IN_B, INPUT_PULLUP);

  s_encPrev = (digitalRead(PIN_IN_A) << 1) | digitalRead(PIN_IN_B);
  attachInterrupt(digitalPinToInterrupt(PIN_IN_A), encISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_IN_B), encISR, CHANGE);
#else
  analogReadResolution(12);
  delay(10);

  long sx = 0, sy = 0;
  for (int i = 0; i < 8; i++) {
    sx += analogRead(PIN_IN_A);
    sy += analogRead(PIN_IN_B);
    delay(2);
  }
  s_joyCx = sx / 8;
  s_joyCy = sy / 8;
#endif

  inputResetActivity();
}

lv_indev_t *inputCreate() {
  lv_indev_drv_init(&s_indevDrv);
  s_indevDrv.type = LV_INDEV_TYPE_ENCODER;
  s_indevDrv.read_cb = inputRead;
  s_indev = lv_indev_drv_register(&s_indevDrv);
  return s_indev;
}

void inputSetGroup(lv_group_t *group) {
  // group 允许为 NULL：关闭输入法且没有父 group 时用于安全解绑
  if (s_indev) lv_indev_set_group(s_indev, group);
}

void inputSetNavigationHandler(void (*cb)(int8_t dx, int8_t dy)) {
  s_navCb = cb;
}

void inputClearNavigationHandler() {
  s_navCb = NULL;
}

#if INPUT_TYPE == INPUT_ENCODER
int8_t inputJoyX() { return 0; }
int8_t inputJoyY() { return 0; }
#else
/* 游戏用来做连续控制：不做重复节流，读一次返回当前方向 */
int8_t inputJoyX() {
  return joyDir(analogRead(PIN_IN_A), s_joyCx);
}

int8_t inputJoyY() {
  return joyDir(analogRead(PIN_IN_B), s_joyCy);
}
#endif

void inputRead(lv_indev_drv_t *drv, lv_indev_data_t *data) {
  LV_UNUSED(drv);

  int16_t diff = 0;
  int8_t navDx = 0;
  int8_t navDy = 0;

#if INPUT_TYPE == INPUT_ENCODER
  static int32_t lastPos = 0;
  int32_t pos = s_encPos;
  int32_t d = pos - lastPos;
  lastPos = pos;

  if (d > 3) d = 3;
  if (d < -3) d = -3;
  diff = (int16_t)d;
#else
  joyPoll(&navDx, &navDy);
  if (s_navCb) {
    diff = 0;                     // 方向导航模式不再产生线性 enc_diff
  } else {
    diff = navDx ? navDx : navDy; // 无导航处理器时保持原线性焦点切换
  }
#endif

  bool pressed = readButton();
  bool moved = (diff != 0 || navDx != 0 || navDy != 0);

  if (s_dimmed) {
    if (moved || pressed) {
      s_dimmed = false;
      s_wakeLatch = pressed;
      s_lastActivity = millis();
      blFadeTo(g_cfg.brightness, 180);

      data->enc_diff = 0;
      data->state = LV_INDEV_STATE_RELEASED;
      return;
    }
  }

  if (s_wakeLatch) {
    data->enc_diff = 0;
    data->state = LV_INDEV_STATE_RELEASED;
    if (!pressed) s_wakeLatch = false;
    return;
  }

  data->enc_diff = diff;
  data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;

  // 方向导航回调在 indev read（LVGL 定时器上下文）中执行，不在 ISR 中
  if (s_navCb && (navDx != 0 || navDy != 0)) s_navCb(navDx, navDy);

  if (moved || pressed) s_lastActivity = millis();
}

void inputActivity() {
  s_lastActivity = millis();
  if (s_dimmed) {
    s_dimmed = false;
    blFadeTo(g_cfg.brightness, 180);
  }
}

void inputResetActivity() {
  s_lastActivity = millis();
}

void autoDimTick() {
  if (g_cfg.timeoutIdx == 0 || s_dimmed) return;

  uint32_t timeout = (uint32_t)kTimeoutSec[g_cfg.timeoutIdx] * 1000U;
  if (timeout == 0) return;

  if (millis() - s_lastActivity >= timeout) {
    s_dimmed = true;
    blFadeTo(0, 450);
  }
}
