#include "web.h"
#include "config.h"
#include "settings.h"
#include "backlight.h"
#include "input.h"
#include "net.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Update.h>

static WebServer s_server(80);
static DNSServer s_dns;
static bool s_dnsOn = false;
static uint32_t s_dnsNextTry = 0;

static uint32_t s_lastSave = 0;
static bool s_needSave = false;

static const char kPage[] PROGMEM = R"HTML(
<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32-S3 屏幕控制</title>
<style>
:root{color-scheme:dark}
body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;
background:radial-gradient(circle at 50% 0,#13202b,#070b10);color:#e9f1f7;
font-family:system-ui,-apple-system,"Segoe UI",sans-serif}
.card{width:min(86vw,360px);padding:24px;border-radius:20px;background:#141c25;
border:1px solid #2a3644;box-shadow:0 20px 60px rgba(0,0,0,.45)}
h1{font-size:18px;margin:0 0 4px;color:#2dd4bf}
p{margin:0;color:#8a99a8;font-size:13px}
.val{font-size:52px;font-weight:600;margin:18px 0 4px}
input[type=range]{width:100%;accent-color:#2dd4bf;height:32px}
.meta{margin-top:16px;font-size:12px;color:#8a99a8;line-height:1.6}
.net{color:#e9f1f7}
a{color:#2dd4bf;text-decoration:none;font-size:13px}
</style>
</head>
<body>
<div class="card">
<h1>屏幕背光</h1>
<p>ESP32-S3 · ST7735S</p>
<div class="val"><span id="v">--</span><span style="font-size:20px">%</span></div>
<input id="b" type="range" min="5" max="100" step="1">
<div class="meta net" id="net">正在读取网络状态...</div>
<div class="meta" id="meta">IP --</div>
<div class="meta"><a href="/config">Wi-Fi 配网 / 修改网络 →</a></div>
<div class="meta"><a href="/update">固件在线更新 →</a></div>
</div>
<script>
const b=document.getElementById('b'),v=document.getElementById('v');
const m=document.getElementById('meta'),n=document.getElementById('net');
function load(){
  fetch('/state').then(r=>r.json()).then(d=>{
    b.value=d.b;v.textContent=d.b;
    n.textContent=(d.ap?'AP 配网模式':(d.conn?'WiFi 已连接':'WiFi 未连接'))
      +(d.ssid?' · '+d.ssid:'');
    m.textContent=(d.ap?'热点 IP ':'IP ')+(d.ip||'--')
      +(d.ap?'':' · 信号 '+(d.rssi||0)+' dBm');
  }).catch(()=>{n.textContent='连接断开';m.textContent='';});
}
b.addEventListener('input',()=>{v.textContent=b.value;fetch('/set?b='+b.value);});
load();
setInterval(load,5000);
</script>
</body>
</html>
)HTML";

static const char kConfigPage[] PROGMEM = R"HTML(
<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32-S3 Wi-Fi 配网</title>
<style>
:root{color-scheme:dark}
*{box-sizing:border-box}
body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;
background:radial-gradient(circle at 50% 0,#13202b,#070b10);color:#e9f1f7;
font-family:system-ui,-apple-system,"Segoe UI",sans-serif;padding:16px}
.card{width:min(92vw,380px);padding:22px;border-radius:20px;background:#141c25;
border:1px solid #2a3644;box-shadow:0 20px 60px rgba(0,0,0,.45)}
h1{font-size:19px;margin:0 0 4px;color:#2dd4bf}
.sub{font-size:12px;color:#8a99a8;line-height:1.6;margin:0 0 16px}
label{display:block;font-size:12px;color:#8a99a8;margin:12px 0 6px}
input,select{width:100%;padding:11px 12px;border-radius:10px;border:1px solid #2a3644;
background:#0f161e;color:#e9f1f7;font-size:14px;outline:none}
input:focus,select:focus{border-color:#2dd4bf}
.row{display:flex;gap:8px;margin-top:8px}
button{flex:1;padding:11px 12px;border-radius:10px;border:1px solid #2a3644;
background:#1e2833;color:#e9f1f7;font-size:14px;cursor:pointer}
button.primary{background:#2dd4bf;border-color:#2dd4bf;color:#06221d;font-weight:600}
button.ghost{background:transparent}
.status{font-size:12px;color:#8a99a8;min-height:18px;margin-top:10px}
.foot{font-size:11px;color:#6f7f8f;line-height:1.6;margin-top:16px}
a{color:#fbbf24;font-size:12px;text-decoration:none}
</style>
</head>
<body>
<div class="card">
<h1>Wi-Fi 配网</h1>
<p class="sub">首次使用会自动开启热点。连接热点后，在下方选择或输入 Wi-Fi，保存后设备重启并连接。</p>
<div class="status" id="apinfo"></div>

<form method="post" action="/save">
  <label>附近网络</label>
  <div class="row">
    <select id="nets"><option value="">点击右侧扫描</option></select>
    <button type="button" class="ghost" style="flex:0 0 92px" onclick="doScan()">扫描</button>
  </div>

  <label>Wi-Fi 名称 (SSID)</label>
  <input id="ssid" name="ssid" maxlength="32" required placeholder="选择上方网络或手动输入">

  <label>Wi-Fi 密码</label>
  <input name="pass" type="password" maxlength="63" placeholder="开放网络留空；WPA 至少 8 位">

  <div class="row">
    <button type="submit" class="primary">保存并重启</button>
  </div>
  <div class="status" id="status"></div>
</form>

<div class="foot">
  默认配网热点：ESP32-S3-Config-xxxx / 密码 12345678<br>
  保存后热点会关闭；若无法连接，20 秒后会自动重新开启热点。<br>
  <a href="/forget" onclick="return confirm('清除已保存的 Wi-Fi，并重新进入配网热点？')">忘记已保存的网络</a>
</div>
</div>
<script>
const sel=document.getElementById('nets');
const ssid=document.getElementById('ssid');
const status=document.getElementById('status');
const apinfo=document.getElementById('apinfo');
fetch('/state').then(r=>r.json()).then(d=>{
  apinfo.textContent=d.ap
    ? '配网热点：'+d.ssid+' · '+d.ip
    : '当前网络：'+(d.ssid||'--')+' · '+(d.ip||'--');
}).catch(()=>{});
sel.addEventListener('change',()=>{ if(sel.value) ssid.value=sel.value; });
function doScan(){
  status.textContent='正在扫描附近网络...';
  fetch('/scan').then(r=>r.json()).then(list=>{
    sel.innerHTML='';
    if(!list.length){ sel.appendChild(new Option('未发现网络','')); status.textContent='未发现网络'; return; }
    sel.appendChild(new Option('请选择网络',''));
    list.forEach(n=>{
      const lock=n.e?' [加密]':'';
      const o=new Option(n.s+lock+'  ('+n.r+' dBm)',n.s);
      sel.appendChild(o);
    });
    status.textContent='扫描完成，共 '+list.length+' 个网络';
  }).catch(()=>{ status.textContent='扫描失败，请重试'; });
}
</script>
</body>
</html>
)HTML";

static const char kSavedPage[] PROGMEM = R"HTML(
<!doctype html><html lang="zh-CN"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>已保存</title></head>
<body style="background:#070b10;color:#e9f1f7;font-family:system-ui;padding:32px">
<h2 style="color:#2dd4bf">已保存 Wi-Fi</h2>
<p style="color:#8a99a8">设备正在重启并尝试连接，请稍候...</p>
</body></html>
)HTML";

static const char kErrorPage[] PROGMEM = R"HTML(
<!doctype html><html lang="zh-CN"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>参数错误</title></head>
<body style="background:#070b10;color:#e9f1f7;font-family:system-ui;padding:32px">
<h2 style="color:#f87171">保存失败</h2>
<p style="color:#8a99a8">SSID 不能为空且不超过 32 字符；密码需为空或 8-63 位。</p>
<a style="color:#2dd4bf" href="/config">返回</a>
</body></html>
)HTML";

static const char kForgotPage[] PROGMEM = R"HTML(
<!doctype html><html lang="zh-CN"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>已清除</title></head>
<body style="background:#070b10;color:#e9f1f7;font-family:system-ui;padding:32px">
<h2 style="color:#fbbf24">已清除 Wi-Fi</h2>
<p style="color:#8a99a8">设备正在重启并重新开启配网热点...</p>
</body></html>
)HTML";

/* OTA 上传页：XHR + FormData，带百分比进度 */
static const char kUpdatePage[] PROGMEM = R"HTML(
<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>固件在线更新</title>
<style>
body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;
background:radial-gradient(circle at 50% 0,#13202b,#070b10);color:#e9f1f7;
font-family:system-ui,-apple-system,"Segoe UI",sans-serif}
.card{width:min(86vw,360px);padding:24px;border-radius:20px;background:#141c25;
border:1px solid #2a3644;box-shadow:0 20px 60px rgba(0,0,0,.45)}
h1{font-size:18px;margin:0 0 4px;color:#2dd4bf}
p{margin:0 0 14px;color:#8a99a8;font-size:13px;line-height:1.6}
input[type=file]{width:100%;margin:10px 0;font-size:13px;color:#8a99a8}
button{width:100%;padding:11px 12px;border-radius:10px;border:1px solid #2dd4bf;
background:#2dd4bf;color:#06221d;font-size:14px;font-weight:600;cursor:pointer}
#p{font-size:13px;color:#fbbf24;margin-top:12px;min-height:18px}
a{color:#2dd4bf;text-decoration:none;font-size:13px}
</style>
</head>
<body>
<div class="card">
<h1>固件在线更新</h1>
<p>选择编译得到的 .bin 文件（Arduino IDE：项目 → 导出已编译的二进制文件），上传完成后设备自动重启。</p>
<input type="file" id="f" accept=".bin">
<button onclick="go()">开始更新</button>
<div id="p"></div>
<p style="margin-top:14px"><a href="/">← 返回首页</a></p>
</div>
<script>
function go(){
  var f=document.getElementById('f').files[0];
  var p=document.getElementById('p');
  if(!f){p.textContent='请先选择固件文件';return;}
  p.textContent='正在上传 0%';
  var x=new XMLHttpRequest();
  x.upload.onprogress=function(e){
    if(e.lengthComputable)p.textContent='正在上传 '+Math.round(e.loaded/e.total*100)+'%，更新中不要断电';
  };
  x.onload=function(){
    p.textContent=(x.responseText.indexOf('OK')===0)?'更新成功，设备正在重启':'更新失败：'+x.responseText;
  };
  x.onerror=function(){p.textContent='连接中断，请检查设备';};
  var d=new FormData();
  d.append('update',f);
  x.open('POST','/update');
  x.send(d);
}
</script>
</body>
</html>
)HTML";

static String jsonEscape(const String &in) {
  String out;
  out.reserve(in.length() + 8);

  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if ((uint8_t)c >= 0x20) {
      out += c;
    }
  }
  return out;
}

static void handleConfig() {
  s_server.send_P(200, "text/html; charset=utf-8", kConfigPage);
}

static void handleRoot() {
  // AP 模式根页面即配网页；STA 模式为背光 + 网络状态仪表盘
  if (netApActive()) {
    handleConfig();
    return;
  }
  s_server.send_P(200, "text/html; charset=utf-8", kPage);
}

// 常见 Captive Portal 探测路径：
// AP 模式下重定向到 192.168.4.1 触发系统门户；STA 模式返回 204 表示联网正常
static void handleCaptive() {
  if (netApActive()) {
    s_server.sendHeader("Location", "http://192.168.4.1/", true);
    s_server.send(302, "text/plain; charset=utf-8", "");
  } else {
    s_server.send(204, "text/plain; charset=utf-8", "");
  }
}

static void handleNotFound() {
  if (netApActive()) {
    // DNS 已把任意域名指向热点，这里再把未知路径引导到配网页
    s_server.sendHeader("Location", "http://192.168.4.1/", true);
    s_server.send(302, "text/plain; charset=utf-8", "");
    return;
  }
  s_server.send(404, "text/plain; charset=utf-8", "not found");
}

static void handleState() {
  bool ap = netApActive();
  String ssid = ap ? netApSSID() : netSSID();
  String ip = ap ? netApIP() : netIP();

  String json;
  json.reserve(220);
  json += "{\"b\":";
  json += String((unsigned)g_cfg.brightness);
  json += ",\"ap\":";
  json += ap ? 1 : 0;
  json += ",\"conn\":";
  json += netConnected() ? 1 : 0;
  json += ",\"ssid\":\"";
  json += jsonEscape(ssid);
  json += "\",\"ip\":\"";
  json += jsonEscape(ip);
  json += "\",\"rssi\":";
  json += String(netRSSI());
  json += ",\"gw\":\"";
  json += jsonEscape(netGateway());
  json += "\",\"dns\":\"";
  json += jsonEscape(netDNS());
  json += "\",\"mac\":\"";
  json += jsonEscape(netMAC());
  json += "\",\"ch\":";
  json += String(netChannel());
  json += '}';

  s_server.send(200, "application/json", json);
}

static void handleSet() {
  if (!s_server.hasArg("b")) {
    s_server.send(400, "text/plain", "missing b");
    return;
  }

  int value = s_server.arg("b").toInt();
  if (value < 5) value = 5;
  if (value > 100) value = 100;

  g_cfg.brightness = (uint8_t)value;
  g_brightnessDirty = true;
  s_needSave = true;

  inputActivity();
  blSetPercent((uint8_t)value);

  s_server.send(200, "text/plain", "ok");
}

static void handleScan() {
  // 复用 net.cpp 的后台扫描任务：结果已按 RSSI 从强到弱排序
  netScanStart();   // 已有扫描在跑时返回 false，直接等待其完成即可

  uint32_t start = millis();
  while (netScanRunning() && (millis() - start) < 10000) {
    delay(50);
  }

  String json;
  json.reserve(1200);
  json += '[';

  bool first = true;
  if (netScanReady()) {
    int count = netScanCount();
    for (int i = 0; i < count; i++) {
      const NetScanEntry *e = netScanGet(i);
      if (!e || !e->ssid[0]) continue;

      if (!first) json += ',';
      first = false;
      json += "{\"s\":\"";
      json += jsonEscape(String(e->ssid));
      json += "\",\"r\":";
      json += String((int)e->rssi);
      json += ",\"e\":";
      json += e->enc ? 1 : 0;
      json += '}';
    }
  }
  json += ']';

  s_server.send(200, "application/json", json);
}

static void handleSave() {
  String ssid = s_server.arg("ssid");
  String pass = s_server.arg("pass");
  ssid.trim();

  if (ssid.length() == 0 || ssid.length() > 32 ||
      (pass.length() > 0 && (pass.length() < 8 || pass.length() > 63))) {
    s_server.send_P(400, "text/html; charset=utf-8", kErrorPage);
    return;
  }

  // netSetCredentials 内部再校验并写入 NVS，保证与设备端配网使用同一条路径
  if (!netSetCredentials(ssid.c_str(), pass.c_str())) {
    s_server.send_P(500, "text/html; charset=utf-8", kErrorPage);
    return;
  }

  s_server.send_P(200, "text/html; charset=utf-8", kSavedPage);
  delay(1200);
  ESP.restart();
}

static void handleForget() {
  cfgWifiClear();
  s_server.send_P(200, "text/html; charset=utf-8", kForgotPage);
  delay(1200);
  ESP.restart();
}

/* ---------------- OTA 在线更新 ---------------- */
static void handleUpdateGet() {
  s_server.send_P(200, "text/html; charset=utf-8", kUpdatePage);
}

/* 上传分片到达时逐块写入 OTA 分区（在 webLoop 任务上下文中阻塞执行，
 * 屏幕会短暂停帧属正常现象；写 flash 期间 WiFi 保持连接 */
static void handleUpdateUpload() {
  HTTPUpload &up = s_server.upload();

  if (up.status == UPLOAD_FILE_START) {
    Serial.printf("OTA: start %s\n", up.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      Update.printError(Serial);
    }
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (Update.write(up.buf, up.currentSize) != up.currentSize) {
      Update.printError(Serial);
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (Update.end(true)) {
      Serial.printf("OTA: ok, %u bytes\n", (unsigned)up.totalSize);
    } else {
      Update.printError(Serial);
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    Serial.println("OTA: aborted");
  }
}

static void handleUpdateDone() {
  bool ok = Update.isFinished() && !Update.hasError();
  s_server.send(200, "text/plain; charset=utf-8", ok ? "OK" : "FAIL");
  if (ok) {
    delay(1000);
    ESP.restart();
  }
}

// AP 激活时启动 Captive Portal DNS（所有域名 -> 192.168.4.1），AP 关闭时停止。
// core 3.x 的 DNSServer 基于 AsyncUDP 回调，无需在 loop 中 processNextRequest()。
static void captiveDnsTick() {
  bool ap = netApActive();

  if (ap && !s_dnsOn) {
    uint32_t now = millis();
    if ((int32_t)(now - s_dnsNextTry) >= 0) {
      s_dnsNextTry = now + 2000;
      if (s_dns.start(53, "*", WiFi.softAPIP())) {
        s_dnsOn = true;
        Serial.println("Captive DNS: * -> 192.168.4.1:53");
      } else {
        Serial.println("Captive DNS: start failed");
      }
    }
  } else if (!ap && s_dnsOn) {
    s_dns.stop();
    s_dnsOn = false;
    Serial.println("Captive DNS: stopped");
  }
}

void webBegin() {
  s_server.on("/", HTTP_GET, handleRoot);
  s_server.on("/config", HTTP_GET, handleConfig);
  s_server.on("/state", HTTP_GET, handleState);
  s_server.on("/set", HTTP_GET, handleSet);

  s_server.on("/scan", HTTP_GET, handleScan);
  s_server.on("/save", HTTP_POST, handleSave);
  s_server.on("/forget", HTTP_GET, handleForget);
  s_server.on("/forget", HTTP_POST, handleForget);

  s_server.on("/update", HTTP_GET, handleUpdateGet);
  s_server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);

  // Captive Portal 常见探测路径
  s_server.on("/generate_204", HTTP_GET, handleCaptive);          // Android
  s_server.on("/gen_204", HTTP_GET, handleCaptive);               // Android（部分版本）
  s_server.on("/hotspot-detect.html", HTTP_GET, handleCaptive);   // iOS / macOS
  s_server.on("/library/test/success.html", HTTP_GET, handleCaptive);
  s_server.on("/canonical.html", HTTP_GET, handleCaptive);
  s_server.on("/connecttest.txt", HTTP_GET, handleCaptive);       // Windows
  s_server.on("/ncsi.txt", HTTP_GET, handleCaptive);
  s_server.on("/redirect", HTTP_GET, handleCaptive);

  s_server.onNotFound(handleNotFound);
  s_server.begin();
  Serial.println("Web: HTTP server started on port 80");
}

void webLoop() {
  // 背光值异步落盘，避免拖动滑块时频繁写 NVS
  if (s_needSave && (millis() - s_lastSave) > 800) {
    cfgSaveBrightness();
    s_lastSave = millis();
    s_needSave = false;
  }

  captiveDnsTick();
  if (s_dnsOn) {
    // core 3.x 中为空实现，DNS 由 AsyncUDP 回调处理；保留调用以兼容旧核心
    s_dns.processNextRequest();
  }

  bool connected = netConnected();
  bool ap = netApActive();

  // 确认 webLoop 确实在运行；若连不上 80 端口，看这里是否每 5 秒有输出
  static uint32_t s_lastWebDiag = 0;
  if (millis() - s_lastWebDiag > 5000) {
    s_lastWebDiag = millis();
    Serial.printf("WebLoop: conn=%d ap=%d heap=%u\n",
                  (int)connected, (int)ap, (unsigned)ESP.getFreeHeap());
  }

  static bool wasConnected = false;
  if (connected && !wasConnected) {
    Serial.printf("Web: http://%s   http://%s.local\n",
                  WiFi.localIP().toString().c_str(), MDNS_HOSTNAME);
  }
  wasConnected = connected;

  // 关键：AP 模式下 WiFi.status() 不是 WL_CONNECTED，但客户端仍连在热点上
  if (!connected && !ap) return;

  s_server.handleClient();
}
