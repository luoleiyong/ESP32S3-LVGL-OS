#include "net.h"
#include "config.h"
#include "settings.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <string.h>

static char s_ssid[33];
static char s_pass[64];
static char s_apSsid[33];

static bool s_hasCreds = false;
static bool s_apActive = false;
// 上一次 loop 的 STA 连接状态，用于只在“连上”的切换沿关闭热点
static bool s_wasConnected = false;

// 连接失败/断开计时起点；0 表示当前已连接（或尚未开始计时）
static uint32_t s_failSince = 0;
// 下一次允许重试 STA 的时间
static uint32_t s_nextAttempt = 0;

static bool s_mdnsOn = false;
static uint32_t s_mdnsNextTry = 0;

static NetScanEntry s_scan[NET_SCAN_MAX];
static volatile bool s_scanRunning = false;
static volatile bool s_scanReady = false;
static volatile int s_scanCount = 0;

/* ---------------- mDNS（仅 STA 已连接时启用） ---------------- */

static void mdnsStart(uint32_t now) {
  if (s_mdnsOn) return;
  if (!MDNS.begin(MDNS_HOSTNAME)) {
    // 启动失败（例如名称冲突）稍后重试，避免每个 loop 都占用资源
    s_mdnsNextTry = now + 5000;
    Serial.println("mDNS: start failed");
    return;
  }
  MDNS.addService("http", "tcp", 80);
  s_mdnsOn = true;
  Serial.printf("mDNS: http://%s.local\n", MDNS_HOSTNAME);
}

static void mdnsStop() {
  if (!s_mdnsOn) return;
  MDNS.end();
  s_mdnsOn = false;
}

bool netConfigured() {
  return s_hasCreds;
}

bool netHasCreds() {
  return s_hasCreds;
}

bool netApActive() {
  return s_apActive;
}

void netStartAP() {
  if (s_apActive) return;

  uint64_t mac = ESP.getEfuseMac();
  snprintf(s_apSsid, sizeof(s_apSsid), "%s-%04X", AP_SSID_PREFIX,
           (unsigned)(mac & 0xFFFF));

  // AP + STA 共存：热点配网时仍可扫描附近网络；已有 STA 连接时启动热点也不会
  // 把当前连接切断。
  WiFi.mode(WIFI_AP_STA);

  bool ok;
  if (strlen(AP_PASSWORD) >= 8) {
    ok = WiFi.softAP(s_apSsid, AP_PASSWORD);
  } else {
    ok = WiFi.softAP(s_apSsid);
  }

  s_apActive = ok;
  if (ok) {
    Serial.printf("AP: %s / %s  http://%s\n", s_apSsid,
                  strlen(AP_PASSWORD) ? AP_PASSWORD : "(open)",
                  WiFi.softAPIP().toString().c_str());
  } else {
    Serial.println("AP: start failed");
  }
}

void netStopAP() {
  if (!s_apActive) return;

  // softAPdisconnect(true) 内部会把模式从 AP_STA 切回 STA，不会断开已连接的 STA
  WiFi.softAPdisconnect(true);
  s_apActive = false;

  // 手动关闭热点后重新开始 20 秒计时；若已连接则保持 0
  s_failSince = netConnected() ? 0 : millis();
}

void netBegin() {
  WiFi.persistent(false);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.setHostname(MDNS_HOSTNAME);   // DHCP 主机名，便于路由器识别

  s_hasCreds = cfgWifiLoad(s_ssid, sizeof(s_ssid), s_pass, sizeof(s_pass));

  if (s_hasCreds) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(s_ssid, s_pass);
    s_failSince = millis();
    s_nextAttempt = millis() + WIFI_RETRY_MS;
    Serial.printf("Wi-Fi: connecting to %s ...\n", s_ssid);
  } else {
    Serial.println("Wi-Fi: no credentials, start AP");
    netStartAP();
  }

  configTime(TZ_OFFSET_SEC, 0, NTP_SERVER_1, NTP_SERVER_2, NTP_SERVER_3);
}

void netLoop() {
  uint32_t now = millis();
  bool conn = (WiFi.status() == WL_CONNECTED);

  if (conn) {
    s_failSince = 0;

    // 只在“未连接 -> 已连接”的切换沿关闭配网热点（DNS 由 webLoop 检测 AP 状态后停止），
    // 避免用户手动开启的热点在下一次 loop 就被立即关闭。
    if (s_apActive && !s_wasConnected) netStopAP();
    s_wasConnected = true;

    if (!s_mdnsOn && (int32_t)(now - s_mdnsNextTry) >= 0) {
      mdnsStart(now);
    }
    return;
  }

  // 未连接：mDNS 无意义，及时释放
  s_wasConnected = false;
  mdnsStop();

  if (s_failSince == 0) s_failSince = now;

  if (!s_hasCreds) return;   // 无凭据时保持 AP，等待网页/设备端配网

  // 20 秒内未连接成功：回退到配网热点，同时继续重试 STA
  if (!s_apActive && (uint32_t)(now - s_failSince) >= AP_FALLBACK_MS) {
    Serial.println("Wi-Fi: connect timeout, fallback to AP");
    netStartAP();
  }

  if ((int32_t)(now - s_nextAttempt) >= 0) {
    // 扫描期间不要发起连接，避免打断扫描；正在关联/DHCP 时也不要打断
    if (s_scanRunning || WiFi.status() == WL_IDLE_STATUS) {
      s_nextAttempt = now + 2000;
    } else {
      s_nextAttempt = now + WIFI_RETRY_MS;
      if (!s_apActive) WiFi.mode(WIFI_STA);
      WiFi.begin(s_ssid, s_pass);
    }
  }
}

bool netConnected() {
  return WiFi.status() == WL_CONNECTED;
}

String netSSID() {
  if (netConnected()) return WiFi.SSID();
  return s_hasCreds ? String(s_ssid) : String();
}

String netIP() {
  return netConnected() ? WiFi.localIP().toString() : String();
}

String netApSSID() {
  return s_apActive ? String(s_apSsid) : String();
}

String netApIP() {
  return s_apActive ? WiFi.softAPIP().toString() : String();
}

int netRSSI() {
  return netConnected() ? WiFi.RSSI() : 0;
}

bool netSetCredentials(const char *ssid, const char *pass) {
  if (!ssid) return false;

  size_t slen = strlen(ssid);
  if (slen == 0 || slen > 32) return false;

  size_t plen = pass ? strlen(pass) : 0;
  if (plen > 0 && (plen < 8 || plen > 63)) return false;

  if (!cfgWifiSave(ssid, pass ? pass : "")) return false;

  strncpy(s_ssid, ssid, sizeof(s_ssid) - 1);
  s_ssid[sizeof(s_ssid) - 1] = 0;
  strncpy(s_pass, pass ? pass : "", sizeof(s_pass) - 1);
  s_pass[sizeof(s_pass) - 1] = 0;

  s_hasCreds = true;

  // 保存后立即尝试连接；AP 保持开启直到 STA 成功
  if (!s_apActive) WiFi.mode(WIFI_STA);
  WiFi.begin(s_ssid, s_pass);
  s_failSince = millis();
  s_nextAttempt = millis() + WIFI_RETRY_MS;
  return true;
}

void netReconnect() {
  if (!s_hasCreds) {
    netStartAP();
    return;
  }

  if (!s_apActive) WiFi.mode(WIFI_STA);
  WiFi.begin(s_ssid, s_pass);
  s_failSince = millis();   // 重新开始 20 秒失败计时
  s_nextAttempt = millis() + WIFI_RETRY_MS;
}

void netForgetAndRestart() {
  cfgWifiClear();

  s_hasCreds = false;
  memset(s_ssid, 0, sizeof(s_ssid));
  memset(s_pass, 0, sizeof(s_pass));

  mdnsStop();
  WiFi.disconnect(true);   // 关闭 STA；重启后无凭据自动进入 AP
  if (s_apActive) {
    WiFi.softAPdisconnect(true);
    s_apActive = false;
  }

  Serial.println("Wi-Fi: credentials cleared, restarting");
  delay(200);
  ESP.restart();
}

/* ---------------- 网络诊断信息 ---------------- */

String netGateway() {
  if (netConnected()) return WiFi.gatewayIP().toString();
  if (s_apActive) return WiFi.softAPIP().toString();   // AP 模式下设备自身即网关
  return String();
}

String netDNS() {
  if (netConnected()) {
    IPAddress dns = WiFi.dnsIP();
    if ((uint32_t)dns != 0) return dns.toString();
  }
  if (s_apActive) return WiFi.softAPIP().toString();   // Captive DNS 指向热点自身
  return String();
}

String netMAC() {
  if (s_apActive && !netConnected()) return WiFi.softAPmacAddress();
  return WiFi.macAddress();
}

int netChannel() {
  int32_t ch = WiFi.channel();   // AP/STA 共用射频，返回当前主信道
  return (ch > 0) ? (int)ch : 0;
}

/* ---------------- 时间同步 ---------------- */

bool netTimeValid() {
  return time(nullptr) > 1700000000;
}

bool netGetTime(struct tm *out) {
  if (!netTimeValid()) return false;
  return getLocalTime(out, 0);
}

void netSyncTime() {
  configTime(TZ_OFFSET_SEC, 0, NTP_SERVER_1, NTP_SERVER_2, NTP_SERVER_3);
}

/* ---------------- Wi-Fi 扫描（后台任务，避免卡住动画） ---------------- */

// 按 RSSI 从强到弱排序（插入排序，条目数 <= NET_SCAN_MAX）
static void sortScanByRssi(NetScanEntry *arr, int n) {
  for (int i = 1; i < n; i++) {
    NetScanEntry key = arr[i];
    int j = i - 1;
    while (j >= 0 && arr[j].rssi < key.rssi) {
      arr[j + 1] = arr[j];
      j--;
    }
    arr[j + 1] = key;
  }
}

static void scanTask(void *param) {
  (void)param;
  int found = WiFi.scanNetworks(false, true);
  int out = 0;

  for (int i = 0; i < found && out < NET_SCAN_MAX; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) continue;

    strncpy(s_scan[out].ssid, ssid.c_str(), 32);
    s_scan[out].ssid[32] = 0;
    s_scan[out].rssi = (int16_t)WiFi.RSSI(i);
    s_scan[out].enc = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
    out++;
  }

  WiFi.scanDelete();
  sortScanByRssi(s_scan, out);

  s_scanCount = out;
  s_scanReady = true;
  s_scanRunning = false;
  vTaskDelete(NULL);
}

bool netScanStart() {
  if (s_scanRunning) return false;

  s_scanReady = false;
  s_scanCount = 0;
  s_scanRunning = true;

  BaseType_t ok = xTaskCreatePinnedToCore(scanTask, "wifi_scan", 8192, NULL, 1, NULL, 0);
  if (ok != pdPASS) {
    s_scanRunning = false;
    return false;
  }
  return true;
}

bool netScanRunning() {
  return s_scanRunning;
}

bool netScanReady() {
  return s_scanReady;
}

int netScanCount() {
  return s_scanCount;
}

const NetScanEntry *netScanGet(int index) {
  if (index < 0 || index >= s_scanCount) return NULL;
  return &s_scan[index];
}
