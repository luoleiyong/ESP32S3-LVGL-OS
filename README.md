<div align="center">

# ESP32-S3 LVGL 智能控制面板

**基于 ESP32-S3 + ST7735S 1.8" 128×160 TFT + 五向摇杆的 LVGL 8.3 嵌入式小系统 · 白底浅色主题 · 摇杆二维导航 · 天气 / 小游戏 / OTA 远程升级**

[![MCU](https://img.shields.io/badge/MCU-ESP32--S3-E7352C?logo=espressif&logoColor=white)](https://www.espressif.com)
[![LVGL](https://img.shields.io/badge/LVGL-8.3.11-3B82F6)](https://lvgl.io)
[![Display](https://img.shields.io/badge/Display-ST7735S%20128%C3%97160-0EA5E9)](docs/ui-preview.png)
[![IDE](https://img.shields.io/badge/IDE-Arduino-00979D?logo=arduino&logoColor=white)](https://www.arduino.cc)
[![Version](https://img.shields.io/badge/version-1.1.0-7C3AED)](https://github.com/luoleiyong/ESP32S3-LVGL-OS)
[![License](https://img.shields.io/badge/license-MIT-success)](./LICENSE)

![UI 预览](docs/ui-preview.png)

<sub>预览图由 <code>docs/ui-preview.html</code> 按 <code>ui_common.h</code> 的颜色令牌与各页面布局代码 1:1 渲染生成，非概念图</sub>

</div>

---

## 这是什么

一个跑在 1.8 寸小屏上的「掌上小系统」：ESP32-S3 驱动 ST7735S 128×160 TFT，用五向摇杆完成全部导航，
界面基于 LVGL 8.3 手写，白底浅色主题、四套强调色可切换。除了调背光、配网、看时间天气，
还内置贪吃蛇、打砖块、像素鸟和骰子，并支持浏览器上传固件在线升级。

## 功能

| 模块 | 说明 |
|---|---|
| 🏠 主页 | 3×4 宫格 + 二维摇杆导航，12 个入口全部代码绘制图标 |
| 💡 背光 | PWM 调光，手动 / Web 端实时调节 |
| 📶 网络 | AP 配网热点 + 设备端扫描 / 输入法配网 + Web 配网，mDNS |
| 🌤 天气 | IP 自动定位当前城市，未来 5 天预报（Open-Meteo，免费无 Key） |
| 🕒 时钟 | NTP 同步、数字时钟、秒进度条 |
| ⏱ 秒表 | 启动 / 暂停 / 计次 / 清零 |
| 🎲 骰子 | 摇一摇 3D 感滚动动画 |
| 🐍 贪吃蛇 | 摇杆转向 + 计分 + 最高分 |
| 🧱 打砖块 | 摇杆连续控制挡板、3 条命、通关判定 |
| 🐦 像素鸟 | 点击起飞、管道随机缺口、计分 |
| ⚙️ 系统 | 芯片 / 内存 / 运行时间诊断信息 |
| 🔧 设置 | 4 套主题色、屏幕自动熄屏时间、恢复默认 |
| ⬆️ 在线更新 | 浏览器上传 `.bin` 固件，OTA 写入并重启 |

## 硬件

- **主控**：ESP32-S3-DevKitC-1
- **屏幕**：ST7735S 1.8" 128×160 SPI TFT
- **输入**：五向摇杆（X/Y 模拟量 + 按下）
- **背光**：GPIO21 PWM 调光

### 接线

| 屏幕引脚 | ESP32-S3 GPIO |
|---|---|
| SDA / MOSI | GPIO11 |
| SCL / SCLK | GPIO12 |
| CS | GPIO10 |
| DC / A0 | GPIO9 |
| RES / RST | GPIO14 |
| BL | GPIO21（PWM） |
| VCC / GND | 3.3V / GND |

| 摇杆引脚 | ESP32-S3 GPIO |
|---|---|
| X（模拟） | GPIO4 |
| Y（模拟） | GPIO5 |
| SW（按下） | GPIO6 |

> 接线改变时同步修改 `config.h` 和 `setup/User_Setup.h`。

## 依赖（Arduino IDE）

| 库 | 版本 |
|---|---|
| ESP32 Arduino Core | 3.3.x |
| LVGL | 8.3.11 |
| TFT_eSPI | 2.5.43 |

### 配置文件放置

1. 把 `setup/lv_conf.h` 复制到 **Arduino libraries 根目录**（与本项目 lvgl 库同级目录），确保：
   - `LV_COLOR_DEPTH 16`
   - `LV_USE_CANVAS 1`
   - `LV_DRAW_COMPLEX 1`
   - `LV_MEM_SIZE` 96KB
2. 把 `setup/User_Setup.h` 覆盖到 `libraries/TFT_eSPI/User_Setup.h`（已配置 FSPI 端口、ST7735_REDTAB、12MHz）。

## 编译与烧录

1. 用 Arduino IDE 打开 `ESP32S3_LVGL_OS/ESP32S3_LVGL_OS.ino`
2. 开发板选择 **ESP32S3 Dev Module**
3. **分区表选择带 OTA 的方案**（如 `Default 4MB with spiffs`），否则在线更新接口会失败
4. 编译上传（本项目不在 CI 里跑 arduino-cli，均由 Arduino IDE 编译）

## Wi-Fi 配网

- 首次上电无凭据 → 自动开启热点 `ESP32-S3-Config-xxxx`（密码 `12345678`）
- 连接热点后浏览器访问 `http://192.168.4.1`，选择 Wi-Fi 保存并重启
- 也可在设备端「网络」页用摇杆 + 内置输入法配网
- 配网失败 20 秒自动回退热点

## Web 控制台

连接同一局域网后访问 `http://<设备IP>` 或 `http://lvgl-os.local`：

- `/`：背光滑块 + 网络状态
- `/config`：Wi-Fi 配网
- `/update`：固件在线更新（上传 `.bin`）

## 天气配置

`config.h` 中：

```c
#define WEATHER_CITY "北京"     // 定位失败时的兜底
#define WEATHER_LAT  "39.90"
#define WEATHER_LON  "116.40"
```

联网后会自动调用 `ip-api.com` 按公网 IP 定位当前城市并替换坐标，无需手动填写。

## 目录结构

```
ESP32S3_LVGL_OS/
├── ESP32S3_LVGL_OS.ino   # 主程序：显示/触摸初始化、主循环
├── config.h              # 引脚、阈值、版本号等配置
├── ui_*.cpp/.h           # 界面：主题、图标、插画、主页、输入法、配网页
├── app_*.cpp             # 应用：背光、网络、时钟、秒表、骰子、游戏、天气、系统、设置、OTA
├── weather.cpp/.h        # 天气：IP 定位 + Open-Meteo 非阻塞状态机
├── net.cpp/.h            # Wi-Fi 状态机（AP/STA/回退/mDNS/NTP）
├── web.cpp/.h            # Web 服务器：配网、状态、OTA
├── input.cpp/.h          # 摇杆 / 编码器输入
├── settings.cpp/.h       # NVS 配置持久化
├── backlight.cpp/.h      # PWM 背光
├── ui_font_16.c          # 中文字库（Noto Sans SC 16px，4bpp）
├── setup/                # lv_conf.h、User_Setup.h、font_symbols.txt
└── docs/                 # UI 预览图 ui-preview.png 与渲染源 ui-preview.html
```

## 修改界面文案后

`ui_font_16.c` 只包含 `setup/font_symbols.txt` 里列出的字形。新增中文字符时：

```bash
npx lv_font_conv --font NotoSansSC-Regular.ttf --size 16 --bpp 4 \
  --format lvgl --no-compress -r 0x20-0x7F \
  --symbols "$(cat setup/font_symbols.txt)" \
  --lv-include lvgl.h -o ui_font_16.c
```

## 许可证

MIT License
