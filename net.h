#pragma once
#include <Arduino.h>
#include <time.h>

#define NET_SCAN_MAX 20

struct NetScanEntry {
  char ssid[33];
  int16_t rssi;
  bool enc;
};

void netBegin();
void netLoop();
bool netConfigured();     // 已保存 Wi-Fi 凭据
bool netHasCreds();
bool netConnected();
bool netApActive();

String netSSID();
String netIP();
String netApSSID();
String netApIP();
int netRSSI();

bool netSetCredentials(const char *ssid, const char *pass);
void netStartAP();
void netStopAP();
void netReconnect();
void netForgetAndRestart();   // 清除 NVS 凭据并重启（重启后无凭据 -> 自动 AP）

// 网络诊断信息（Task 7）：未连接/不可用时返回空字符串或 0
String netGateway();
String netDNS();
String netMAC();
int netChannel();

bool netTimeValid();
bool netGetTime(struct tm *out);
void netSyncTime();

bool netScanStart();
bool netScanRunning();
bool netScanReady();
int netScanCount();
const NetScanEntry *netScanGet(int index);
