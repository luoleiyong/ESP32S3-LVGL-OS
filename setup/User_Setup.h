#define USER_SETUP_LOADED

/* ESP32-S3 + ST7735S 1.8" 128x160 */
#define ST7735_DRIVER
#define TFT_WIDTH  128
#define TFT_HEIGHT 160

/*
 * ESP32-S3-DevKitC-1 的 GPIO10-13 是 FSPI 原生引脚：
 *   GPIO10=FSPICS0, GPIO11=FSPID(MOSI), GPIO12=FSPICLK, GPIO13=FSPIQ(MISO)
 * 你的接线正好是这一组，所以必须使用 USE_FSPI_PORT（SPI2）。
 * 之前参考的 AndroidCrypto 工程是 Supermini，引脚不同才用 HSPI；
 * 在 DevKitC-1 上用 HSPI 走 GPIO matrix 映射到 FSPI 脚，长颜色数据会错位，
 * 表现为“文字能显示、随后彩色花屏”。
 *
 * USE_FSPI_PORT 同时把 SPI_PORT 设为 2，修正 core 3.x 下 REG_SPI_BASE(FSPI=0)
 * 展开成 0x00/0x1C/0x98 导致的 StoreProhibited。
 */
#define USE_FSPI_PORT
//#define USE_HSPI_PORT

/*
 * 不同批次 1.8" ST7735S 的 GRAM 偏移不同。按顺序尝试，只保留一个：
 *   ST7735_REDTAB     -> 两个 1.8" 128x160 工作项目使用（优先）
 *   ST7735_GREENTAB2  -> 另一批 AliExpress 1.8" 模块使用（偏移 2,1 + MADCTL 0xC0）
 *   ST7735_GREENTAB   -> 偏移 2,1（可能留下 2px 残影）
 *   ST7735_BLACKTAB   -> 偏移 0,0
 */
#define ST7735_REDTAB
//#define ST7735_GREENTAB2
//#define ST7735_GREENTAB
//#define ST7735_BLACKTAB

/* 与 config.h 中的 PIN_TFT_xxx 保持一致；GPIO10-13 也是 S3 HSPI 默认脚 */
#define TFT_MOSI 11
#define TFT_SCLK 12
#define TFT_CS   10
#define TFT_DC    9
#define TFT_RST  14
#define TFT_MISO 13

/* 背光由程序用 LEDC 控制，这里不要定义 TFT_BL */

#define LOAD_GLCD

/* 先 12MHz 验证稳定性；确认不花屏后可逐步尝试 20/27MHz */
#define SPI_FREQUENCY 12000000
#define SPI_READ_FREQUENCY 16000000

/* 颜色反相时取消注释 */
// #define TFT_INVERSION_ON
/* 红蓝互换时取消注释 */
// #define TFT_RGB_ORDER TFT_BGR
