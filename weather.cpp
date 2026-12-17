#include "weather.h"
#include "net.h"
#include "config.h"
#include <WiFi.h>
#include <string.h>

/* 天气拉取全程用主循环状态机，不开 FreeRTOS 任务。
 *
 * 之前的实现把请求放进独立任务并钉在 CPU0。一旦 socket 连接卡住，
 * 任务长时间处于 runnable 状态不让出，CPU0 的 IDLE 任务（优先级 0）
 * 就喂不到看门狗，触发 task_wdt 复位。
 * 改成主循环里每次只推进一步：socket 读取用 available() 非阻塞轮询，
 * 连接超时压到 2 秒，任何一步都不会长时间占住 CPU。 */

#define WX_STEP_IDLE 0
#define WX_STEP_GEO  1
#define WX_STEP_WX   2

static WeatherDay s_days[WEATHER_DAYS];
static volatile bool s_busy = false;
static volatile bool s_valid = false;
static volatile int s_count = 0;
static uint32_t s_nextTry = 0;
static bool s_force = false;

/* 定位结果：开机先用 config.h 的兜底值，IP 定位成功后替换 */
static char s_city[24] = WEATHER_CITY;
static char s_lat[16] = WEATHER_LAT;
static char s_lon[16] = WEATHER_LON;
static bool s_geoDone = false;

/* 状态机现场 */
static int s_step = WX_STEP_IDLE;
static WiFiClient s_client;
static String s_body;
static bool s_hdrDone = false;
static uint32_t s_deadline = 0;

/* ---------------- JSON 小工具 ---------------- */

/* 从 body 里找 "key":[ 之后的一串整数，最多取 maxN 个。小数只取整数部分 */
static int parseNums(const String &body, const char *key, int *out, int maxN) {
  String pat = String("\"") + key + "\":[";
  int p = body.indexOf(pat);
  if (p < 0) return 0;

  p += pat.length();
  int n = 0;
  int len = (int)body.length();

  while (p < len && n < maxN) {
    char c = body[p];
    if (c == ']') break;

    if (c == '-' || (c >= '0' && c <= '9')) {
      bool neg = false;
      if (c == '-') { neg = true; p++; }
      int v = 0;
      bool any = false;
      while (p < len && body[p] >= '0' && body[p] <= '9') {
        v = v * 10 + (body[p] - '0');
        p++;
        any = true;
      }
      if (any) out[n++] = neg ? -v : v;
    } else {
      p++;
    }
  }
  return n;
}

/* 取出 "key":<数字> 的原始文本（保留小数，直接拼进 URL） */
static bool extractNum(const String &body, const char *key, char *out, size_t outLen) {
  String pat = String("\"") + key + "\":";
  int p = body.indexOf(pat);
  if (p < 0) return false;

  p += pat.length();
  int e = p;
  int len = (int)body.length();
  while (e < len) {
    char c = body[e];
    if (c == '-' || c == '.' || (c >= '0' && c <= '9')) e++;
    else break;
  }
  if (e <= p) return false;

  int n = e - p;
  if (n > (int)outLen - 1) n = (int)outLen - 1;
  memcpy(out, body.c_str() + p, n);
  out[n] = 0;
  return true;
}

/* ---------------- 请求状态机 ---------------- */

static void wxEnd(bool ok) {
  s_client.stop();
  s_body = "";
  s_step = WX_STEP_IDLE;
  s_busy = false;
  s_nextTry = millis() + (ok ? WEATHER_TTL_MS : WEATHER_RETRY_MS);
}

/* 发一个 GET 请求；连接超时压到 2 秒，宁可这轮失败重试 */
static bool wxOpen(const char *host, const char *path, int step, uint32_t timeoutMs) {
  s_body = "";
  s_hdrDone = false;
  s_deadline = millis() + timeoutMs;
  s_step = step;

  IPAddress ip;
  if (!WiFi.hostByName(host, ip)) {
    Serial.printf("Wx: dns fail %s\n", host);
    return false;
  }

  s_client.setTimeout(2000);
  if (!s_client.connect(ip, 80)) {
    Serial.printf("Wx: connect fail %s\n", host);
    return false;
  }

  /* 连接建立后把超时改短：读取阶段单次阻塞最多几十毫秒，
   * 不会让主循环（以及 CPU1 的 IDLE 任务）卡住。 */
  s_client.setTimeout(50);

  s_client.print(String("GET ") + path + " HTTP/1.1\r\nHost: " + host +
                 "\r\nConnection: close\r\n\r\n");
  return true;
}

/* 非阻塞读：每次最多处理 60 行，读完立刻返回主循环。
 * 返回 true 表示本轮响应读取结束（正常结束或超时）。 */
static bool wxPump(int maxLen) {
  int guard = 0;
  while (s_client.available() && guard++ < 60) {
    String line = s_client.readStringUntil('\n');
    if (!s_hdrDone) {
      if (line == "\r" || line.length() == 0) s_hdrDone = true;
      continue;
    }
    s_body += line;
    if ((int)s_body.length() > maxLen) return true;
  }

  if ((int32_t)(millis() - s_deadline) >= 0) return true;
  if (!s_client.connected() && !s_client.available()) return true;
  return false;
}

/* 解析 IP 定位结果 */
static bool parseGeo() {
  if (s_body.indexOf("\"status\":\"success\"") < 0) return false;

  char lat[16], lon[16];
  if (!extractNum(s_body, "lat", lat, sizeof(lat))) return false;
  if (!extractNum(s_body, "lon", lon, sizeof(lon))) return false;
  strcpy(s_lat, lat);
  strcpy(s_lon, lon);

  int p = s_body.indexOf("\"city\":\"");
  if (p >= 0) {
    p += 8;
    int e = s_body.indexOf('"', p);
    if (e > p) {
      const char *src = s_body.c_str() + p;
      int n = e - p;
      if (n > (int)sizeof(s_city) - 1) {
        n = (int)sizeof(s_city) - 1;
        /* 别把多字节汉字切成半个 */
        while (n > 0 && ((uint8_t)src[n] & 0xC0) == 0x80) n--;
      }
      memcpy(s_city, src, n);
      s_city[n] = 0;
    }
  }

  Serial.printf("Geo: %s (%s, %s)\n", s_city, s_lat, s_lon);
  return true;
}

/* 解析日预报，返回有效天数 */
static int parseWx() {
  int codes[WEATHER_DAYS] = {0};
  int tmax[WEATHER_DAYS] = {0};
  int tmin[WEATHER_DAYS] = {0};

  int nCode = parseNums(s_body, "weather_code", codes, WEATHER_DAYS);
  int nMax = parseNums(s_body, "temperature_2m_max", tmax, WEATHER_DAYS);
  int nMin = parseNums(s_body, "temperature_2m_min", tmin, WEATHER_DAYS);

  int n = nCode;
  if (nMax < n) n = nMax;
  if (nMin < n) n = nMin;
  if (n > WEATHER_DAYS) n = WEATHER_DAYS;

  for (int i = 0; i < n; i++) {
    s_days[i].code = (int8_t)codes[i];
    s_days[i].tmax = (int8_t)tmax[i];
    s_days[i].tmin = (int8_t)tmin[i];
  }
  return n;
}

static void startWx() {
  String path = String("/v1/forecast?latitude=") + s_lat +
                "&longitude=" + s_lon +
                "&daily=weather_code,temperature_2m_max,temperature_2m_min"
                "&timezone=Asia%2FShanghai&forecast_days=" + String(WEATHER_DAYS);

  if (!wxOpen("api.open-meteo.com", path.c_str(), WX_STEP_WX, 12000)) {
    wxEnd(false);
  }
}

/* ---------------- 对外接口 ---------------- */

void weatherBegin() {
  s_nextTry = millis() + 5000;   /* 开机先等网络就绪 */
}

void weatherLoop() {
  if (!netConnected()) {
    if (s_step != WX_STEP_IDLE) {
      s_client.stop();
      s_body = "";
      s_step = WX_STEP_IDLE;
      s_busy = false;
    }
    return;
  }

  /* 空闲：判断是否该发起新一轮 */
  if (s_step == WX_STEP_IDLE) {
    if (!s_force && (int32_t)(millis() - s_nextTry) < 0) return;

    if (ESP.getFreeHeap() < 18000) {
      s_nextTry = millis() + WEATHER_RETRY_MS;
      return;
    }

    s_force = false;
    s_busy = true;

    if (!s_geoDone) {
      if (!wxOpen("ip-api.com", "/json/?lang=zh-CN&fields=status,city,lat,lon",
                  WX_STEP_GEO, 8000)) {
        wxEnd(false);
      }
      return;
    }

    startWx();
    return;
  }

  /* 读定位结果 */
  if (s_step == WX_STEP_GEO) {
    if (!wxPump(800)) return;
    bool ok = parseGeo();
    if (ok) s_geoDone = true;
    else Serial.println("Geo: parse fail");
    s_client.stop();
    startWx();          /* 定位失败也用兜底坐标继续拉天气 */
    return;
  }

  /* 读天气预报 */
  if (s_step == WX_STEP_WX) {
    if (!wxPump(4000)) return;

    int n = parseWx();
    if (n > 0) {
      s_count = n;
      s_valid = true;
    }
    Serial.printf("Weather: %d days from %s\n", n, s_city);
    wxEnd(n > 0);
    return;
  }
}

void weatherRequest() {
  if (s_busy || !netConnected()) return;
  s_force = true;
  s_nextTry = millis();
}

void weatherRelocate() {
  s_geoDone = false;
  s_force = true;
  s_nextTry = millis();
}

const char *weatherCity() {
  return s_city;
}

bool weatherGeoDone() {
  return s_geoDone;
}

bool weatherBusy() { return s_busy; }
bool weatherValid() { return s_valid; }
int weatherCount() { return s_count; }

const WeatherDay *weatherDay(int index) {
  if (!s_valid || index < 0 || index >= s_count) return NULL;
  return &s_days[index];
}

const char *weatherDesc(int8_t code) {
  if (code == 0) return "晴";
  if (code <= 2) return "多云";
  if (code == 3) return "阴";
  if (code == 45 || code == 48) return "雾";
  if (code >= 51 && code <= 57) return "小雨";
  if (code >= 61 && code <= 67) return "雨";
  if (code >= 71 && code <= 77) return "雪";
  if (code >= 80 && code <= 82) return "阵雨";
  if (code == 85 || code == 86) return "阵雪";
  if (code >= 95) return "雷雨";
  return "多云";
}

int weatherIcon(int8_t code) {
  if (code == 0) return 0;
  if (code <= 3 || code == 45 || code == 48) return 1;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return 3;
  if (code >= 51) return 2;
  return 1;
}
