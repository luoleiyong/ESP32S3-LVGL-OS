#include "settings.h"
#include <Preferences.h>

UiSettings g_cfg = {80, 0, 2};
const uint16_t kTimeoutSec[4] = {0, 30, 60, 120};
volatile bool g_brightnessDirty = false;

static Preferences s_prefs;
static bool s_ready = false;

void cfgLoad() {
  s_ready = s_prefs.begin("lvglos", false);
  if (!s_ready) return;

  g_cfg.brightness = s_prefs.getUChar("bl", 80);
  g_cfg.theme = s_prefs.getUChar("th", 0);
  g_cfg.timeoutIdx = s_prefs.getUChar("to", 2);

  if (g_cfg.brightness < 5) g_cfg.brightness = 5;
  if (g_cfg.brightness > 100) g_cfg.brightness = 100;
  if (g_cfg.theme > 3) g_cfg.theme = 0;
  if (g_cfg.timeoutIdx > 3) g_cfg.timeoutIdx = 2;
}

void cfgSave() {
  if (!s_ready) return;
  s_prefs.putUChar("bl", g_cfg.brightness);
  s_prefs.putUChar("th", g_cfg.theme);
  s_prefs.putUChar("to", g_cfg.timeoutIdx);
}

void cfgSaveBrightness() {
  if (!s_ready) return;
  s_prefs.putUChar("bl", g_cfg.brightness);
}

bool cfgWifiLoad(char *ssid, size_t ssidSize, char *pass, size_t passSize) {
  if (!s_ready || !ssid || ssidSize == 0) return false;

  String s = s_prefs.getString("wssid", "");
  if (s.length() == 0) return false;

  strncpy(ssid, s.c_str(), ssidSize - 1);
  ssid[ssidSize - 1] = 0;

  String p = s_prefs.getString("wpass", "");
  if (pass && passSize > 0) {
    strncpy(pass, p.c_str(), passSize - 1);
    pass[passSize - 1] = 0;
  }
  return true;
}

bool cfgWifiSave(const char *ssid, const char *pass) {
  if (!s_ready || !ssid || strlen(ssid) == 0) return false;

  bool ok = s_prefs.putString("wssid", ssid) > 0;
  if (pass && pass[0]) {
    ok = s_prefs.putString("wpass", pass) > 0 && ok;
  } else {
    s_prefs.remove("wpass");
  }
  return ok;
}

void cfgWifiClear() {
  if (!s_ready) return;
  s_prefs.remove("wssid");
  s_prefs.remove("wpass");
}
