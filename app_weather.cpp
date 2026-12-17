#include "ui_common.h"
#include "weather.h"
#include "config.h"

/* 天气页：城市 + 未来 5 天预报。
 * 图标是 16x16 的 canvas 图元（晴/云/雨/雪），不依赖字体。 */

UiScreen uiWeather = {NULL, NULL, NULL, NULL};

#define WI_PX 16

/* 每行一张画布，各自独立缓冲，避免共享一块静态内存互相覆盖 */
LV_ATTRIBUTE_MEM_ALIGN static uint16_t s_iconBuf[WEATHER_DAYS][WI_PX * WI_PX];

static lv_obj_t *s_vCity = NULL;
static lv_obj_t *s_vState = NULL;
static lv_obj_t *s_rowName[WEATHER_DAYS];
static lv_obj_t *s_rowTemp[WEATHER_DAYS];
static lv_obj_t *s_rowIcon[WEATHER_DAYS];

/* ---------------- 天气小图标 ---------------- */

static void wiRect(lv_obj_t *cv, int x, int y, int w, int h, int r, lv_color_t c) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = c;
  d.bg_opa = LV_OPA_COVER;
  d.radius = r;
  lv_canvas_draw_rect(cv, x, y, w, h, &d);
}

static void wiCircle(lv_obj_t *cv, int cx, int cy, int r, lv_color_t c) {
  wiRect(cv, cx - r, cy - r, r * 2, r * 2, r, c);
}

static void wiSeg(lv_obj_t *cv, int x1, int y1, int x2, int y2, int w, lv_color_t c) {
  lv_point_t p[2] = {{(lv_coord_t)x1, (lv_coord_t)y1}, {(lv_coord_t)x2, (lv_coord_t)y2}};
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = c;
  d.width = w;
  d.opa = LV_OPA_COVER;
  d.round_start = 1;
  d.round_end = 1;
  lv_canvas_draw_line(cv, p, 2, &d);
}

/* 云朵：两个圆 + 一条圆角横条 */
static void wiCloud(lv_obj_t *cv, int y, lv_color_t c) {
  wiCircle(cv, 6, y + 2, 3, c);
  wiCircle(cv, 10, y + 1, 4, c);
  wiRect(cv, 4, y + 2, 9, 3, 2, c);
}

static lv_obj_t *wiCreate(lv_obj_t *parent, int idx, int kind, lv_color_t bg) {
  for (int i = 0; i < WI_PX * WI_PX; i++) s_iconBuf[idx][i] = bg.full;

  lv_obj_t *cv = lv_canvas_create(parent);
  lv_canvas_set_buffer(cv, s_iconBuf[idx], WI_PX, WI_PX, LV_IMG_CF_TRUE_COLOR);
  lv_obj_clear_flag(cv, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(cv, LV_OBJ_FLAG_SCROLLABLE);

  const lv_color_t sunC   = lv_color_hex(0xEA9C09);
  const lv_color_t cloudC = lv_color_hex(0x94A3B8);
  const lv_color_t rainC  = lv_color_hex(0x2563EB);
  const lv_color_t snowC  = lv_color_hex(0x60A5FA);

  if (kind == 0) {
    wiCircle(cv, 8, 8, 4, sunC);
    wiSeg(cv, 8, 1, 8, 2, 1, sunC);
    wiSeg(cv, 8, 14, 8, 15, 1, sunC);
    wiSeg(cv, 1, 8, 2, 8, 1, sunC);
    wiSeg(cv, 14, 8, 15, 8, 1, sunC);
    wiSeg(cv, 3, 3, 4, 4, 1, sunC);
    wiSeg(cv, 12, 12, 13, 13, 1, sunC);
    wiSeg(cv, 12, 3, 13, 4, 1, sunC);
    wiSeg(cv, 3, 12, 4, 13, 1, sunC);
  } else if (kind == 1) {
    wiCloud(cv, 4, cloudC);
  } else if (kind == 2) {
    wiCloud(cv, 1, cloudC);
    wiSeg(cv, 6, 11, 5, 14, 1, rainC);
    wiSeg(cv, 9, 11, 8, 14, 1, rainC);
    wiSeg(cv, 12, 11, 11, 14, 1, rainC);
  } else {
    wiCloud(cv, 1, cloudC);
    wiCircle(cv, 6, 12, 1, snowC);
    wiCircle(cv, 10, 13, 1, snowC);
    wiCircle(cv, 13, 11, 1, snowC);
  }
  return cv;
}

/* ---------------- 页面 ---------------- */

static const char *dayName(int i) {
  switch (i) {
    case 0: return "今天";
    case 1: return "明天";
    case 2: return "后天";
    case 3: return "第4天";
    case 4: return "第5天";
    default: return "--";
  }
}

static void uiWeatherRefresh() {
  lv_label_set_text(s_vCity, weatherCity());

  const WeatherDay *d0 = weatherDay(0);
  if (d0) {
    char s[24];
    snprintf(s, sizeof(s), "%s %d°", weatherDesc(d0->code), (int)d0->tmax);
    lv_label_set_text(s_vState, s);
  } else if (weatherBusy()) {
    lv_label_set_text(s_vState, weatherGeoDone() ? "获取中..." : "定位中...");
  } else {
    lv_label_set_text(s_vState, "无数据");
  }

  char buf[24];
  for (int i = 0; i < WEATHER_DAYS; i++) {
    const WeatherDay *d = weatherDay(i);
    lv_label_set_text(s_rowName[i], dayName(i));

    if (!d) {
      lv_label_set_text(s_rowTemp[i], "--");
      continue;
    }

    snprintf(buf, sizeof(buf), "%d°/%d°", (int)d->tmax, (int)d->tmin);
    lv_label_set_text(s_rowTemp[i], buf);

    /* 图标首次拿到数据后补画 */
    if (!s_rowIcon[i]) {
      lv_obj_t *ic = wiCreate(lv_obj_get_parent(s_rowName[i]), i, weatherIcon(d->code),
                              lv_color_hex(COL_SURFACE2));
      if (ic) {
        lv_obj_align(ic, LV_ALIGN_LEFT_MID, 42, 0);
        s_rowIcon[i] = ic;
      }
    }
  }
}

static void refreshCb(lv_event_t *e) {
  LV_UNUSED(e);
  /* 刷新时连定位一起重做，换了网络/城市也能跟上 */
  weatherRelocate();
  uiWeatherRefresh();
  uiToast("重新定位并更新");
}

void uiWeatherCreate() {
  uiWeather.scr = uiScreenCreate();
  uiWeather.group = lv_group_create();
  lv_group_set_wrap(uiWeather.group, true);
  uiWeather.onShow = uiWeatherRefresh;

  uiTopBar(&uiWeather, "天气", &uiHome);

  /* 头部 + 5 天 + 刷新按钮合计 145px，超过 136px 内容区，
   * 允许纵向滚动，否则「立即刷新」会被裁掉 */
  lv_obj_t *content = uiContent(uiWeather.scr, true);
  lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(content, 0, 0);
  lv_obj_set_style_pad_top(content, UI_SP_XS, 0);

  /* 城市 + 今日概况 */
  lv_obj_t *head = lv_obj_create(content);
  lv_obj_remove_style_all(head);
  lv_obj_set_size(head, LV_PCT(100), 18);
  lv_obj_clear_flag(head, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(head, LV_OBJ_FLAG_CLICKABLE);

  s_vCity = uiLabel(head, WEATHER_CITY, &ui_font_16, COL_TEXT);
  lv_obj_align(s_vCity, LV_ALIGN_LEFT_MID, 2, 0);

  s_vState = uiLabel(head, "获取中...", &ui_font_16, COL_MUTED);
  lv_obj_align(s_vState, LV_ALIGN_RIGHT_MID, -2, 0);

  /* 5 天列表 */
  for (int i = 0; i < WEATHER_DAYS; i++) {
    lv_obj_t *row = lv_obj_create(content);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_PCT(100), 21);
    lv_obj_set_style_bg_color(row, lv_color_hex(COL_SURFACE2), 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(row, UI_R_S, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);

    s_rowName[i] = uiLabel(row, dayName(i), &ui_font_16, COL_TEXT);
    lv_obj_align(s_rowName[i], LV_ALIGN_LEFT_MID, 4, 0);

    s_rowTemp[i] = uiLabel(row, "--", &ui_font_16, COL_TEXT);
    lv_obj_align(s_rowTemp[i], LV_ALIGN_RIGHT_MID, -4, 0);

    s_rowIcon[i] = NULL;
  }

  uiWeather.first = uiRow(content, uiWeather.group, "立即刷新", NULL, refreshCb, NULL);

  uiWeatherRefresh();
}
