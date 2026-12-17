#include "ui_input.h"
#include "ui_common.h"
#include "input.h"

#include <Arduino.h>
#include <string.h>

enum {
  ACT_DEL = 1000,
  ACT_SHIFT,
  ACT_PAGE,
  ACT_SPACE,
  ACT_OK,
  ACT_CANCEL
};

static lv_obj_t *s_modal = NULL;
static lv_obj_t *s_kb = NULL;
static lv_obj_t *s_textLabel = NULL;
static lv_obj_t *s_hint = NULL;
static lv_obj_t *s_pageLabel = NULL;
static lv_group_t *s_group = NULL;
static lv_group_t *s_parent = NULL;

// 当前 group 内所有键，用于方向感知导航（按坐标选最近的键）
static lv_obj_t *s_keys[40];
static uint8_t s_keyCount = 0;
static uint8_t s_topCount = 0;   // 顶部翻页/取消键数量，重建键盘时保留

static lv_style_t s_keyStyle;
static lv_style_t s_keyFocus;
static bool s_stylesReady = false;

static char s_text[65];
static uint8_t s_len = 0;
static uint8_t s_maxLen = 63;
static bool s_password = true;
static bool s_shift = false;
static uint8_t s_page = 0;   // 0=字母, 1=数字/符号

static UiInputDoneCb s_cb = NULL;
static void *s_user = NULL;
static bool s_finishOk = false;
static bool s_closing = false;

static void imeRefresh();
static void keyAction(uintptr_t code);
static void rebuildKeys();

static void ensureStyles() {
  if (s_stylesReady) return;

  lv_style_init(&s_keyStyle);
  lv_style_set_bg_color(&s_keyStyle, lv_color_hex(COL_SURFACE2));
  lv_style_set_bg_opa(&s_keyStyle, LV_OPA_COVER);
  lv_style_set_radius(&s_keyStyle, 5);
  /* 白底上按键必须有一圈描边，否则和背景糊在一起 */
  lv_style_set_border_width(&s_keyStyle, 1);
  lv_style_set_border_color(&s_keyStyle, lv_color_hex(COL_LINE));
  lv_style_set_pad_all(&s_keyStyle, 0);

  lv_style_init(&s_keyFocus);
  lv_style_set_bg_color(&s_keyFocus, lv_color_hex(uiAccentColor()));
  lv_style_set_bg_opa(&s_keyFocus, LV_OPA_COVER);
  lv_style_set_radius(&s_keyFocus, 4);
  lv_style_set_border_width(&s_keyFocus, 0);

  s_stylesReady = true;
}

static lv_obj_t *makeKey(lv_obj_t *parent, int x, int y, int w, int h,
                         const char *label, uintptr_t code) {
  lv_obj_t *k = lv_obj_create(parent);
  lv_obj_remove_style_all(k);
  lv_obj_set_size(k, w, h);
  lv_obj_set_pos(k, x, y);
  lv_obj_add_flag(k, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(k, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_style(k, &s_keyStyle, 0);
  lv_obj_add_style(k, &s_keyFocus, LV_STATE_FOCUSED);
  lv_obj_add_event_cb(k, [](lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    if (s_closing) return;
    keyAction((uintptr_t)lv_event_get_user_data(e));
  }, LV_EVENT_CLICKED, (void *)code);

  lv_obj_t *lbl = lv_label_create(k);
  lv_label_set_text(lbl, label);
  lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(lbl, lv_color_hex(COL_TEXT), 0);
  lv_obj_center(lbl);

  if (s_group) lv_group_add_obj(s_group, k);

  if (s_keyCount < sizeof(s_keys) / sizeof(s_keys[0])) s_keys[s_keyCount++] = k;

  return k;
}

// ---------------------------------------------------------------------------
// 输入法关闭
// ---------------------------------------------------------------------------
static void imeFinish() {
  if (!s_modal) return;

  char result[65];
  strncpy(result, s_text, sizeof(result) - 1);
  result[sizeof(result) - 1] = 0;

  UiInputDoneCb cb = s_cb;
  void *ud = s_user;
  lv_group_t *parent = s_parent;

  inputClearNavigationHandler();
  inputSetGroup(parent);

  if (s_group) {
    lv_group_del(s_group);
    s_group = NULL;
  }
  if (s_modal) {
    lv_obj_del(s_modal);
    s_modal = NULL;
  }

  s_kb = NULL;
  s_textLabel = NULL;
  s_hint = NULL;
  s_pageLabel = NULL;
  s_keyCount = 0;
  s_topCount = 0;
  s_cb = NULL;
  s_user = NULL;
  s_parent = NULL;
  s_closing = false;

  if (s_finishOk && cb) cb(result, ud);
}

static void closeAsync(void *) {
  imeFinish();
}

static void requestClose(bool ok) {
  if (!s_modal || s_closing) return;
  s_finishOk = ok;
  s_closing = true;
  lv_async_call(closeAsync, NULL);
}

static void updateHint() {
  if (!s_hint) return;
  if (s_shift) {
    lv_label_set_text(s_hint, "大写");
  } else {
    lv_label_set_text(s_hint, "A/a  OK 保存");
  }
}

static void imeRefresh() {
  if (!s_textLabel) return;

  char out[24];
  int o = 0;
  // 文本窗口：只显示末尾 10 个字符，超出时左侧加 '<' 提示已滚动
  int start = (s_len > 10) ? (int)s_len - 10 : 0;

  if (start > 0) out[o++] = '<';
  for (int i = start; i < s_len; i++) {
    out[o++] = s_password ? '*' : s_text[i];
  }
  out[o++] = '_';
  out[o] = 0;

  lv_label_set_text(s_textLabel, out);
  updateHint();
}

static void appendChar(char c) {
  if (s_len >= s_maxLen) return;
  s_text[s_len++] = c;
  s_text[s_len] = 0;
  imeRefresh();
}

static void keyAction(uintptr_t code) {
  if (code == ACT_DEL) {
    if (s_len > 0) {
      s_text[--s_len] = 0;
      imeRefresh();
    }
    return;
  }

  if (code == ACT_SHIFT) {
    s_shift = !s_shift;
    updateHint();
    return;
  }

  if (code == ACT_PAGE) {
    s_page = s_page ? 0 : 1;
    s_shift = false;   // 翻页后不保留 Shift，避免误解
    rebuildKeys();
    return;
  }

  if (code == ACT_SPACE) {
    appendChar(' ');
    return;
  }

  if (code == ACT_OK) {
    requestClose(true);
    return;
  }

  if (code == ACT_CANCEL) {
    requestClose(false);
    return;
  }

  char c = (char)code;
  if (s_shift && c >= 'a' && c <= 'z') {
    c = (char)(c - 'a' + 'A');
    s_shift = false;
  }
  appendChar(c);
}

static void buildLetters() {
  static const char *row1 = "abcdefgh";
  static const char *row2 = "ijklmnop";
  static const char *row3 = "qrstuvwx";

  for (int i = 0; i < 8; i++) {
    char tmp[2] = {row1[i], 0};
    makeKey(s_kb, 4 + i * 15, 2, 14, 18, tmp, (uintptr_t)(unsigned char)row1[i]);
  }
  for (int i = 0; i < 8; i++) {
    char tmp[2] = {row2[i], 0};
    makeKey(s_kb, 4 + i * 15, 22, 14, 18, tmp, (uintptr_t)(unsigned char)row2[i]);
  }
  for (int i = 0; i < 8; i++) {
    char tmp[2] = {row3[i], 0};
    makeKey(s_kb, 4 + i * 15, 42, 14, 18, tmp, (uintptr_t)(unsigned char)row3[i]);
  }

  makeKey(s_kb, 4, 62, 14, 18, "y", (uintptr_t)'y');
  makeKey(s_kb, 19, 62, 14, 18, "z", (uintptr_t)'z');
  makeKey(s_kb, 34, 62, 14, 18, "S", ACT_SHIFT);
  makeKey(s_kb, 49, 62, 14, 18, LV_SYMBOL_BACKSPACE, ACT_DEL);
  makeKey(s_kb, 64, 62, 29, 18, "SPC", ACT_SPACE);
  makeKey(s_kb, 94, 62, 29, 18, "OK", ACT_OK);
}

static void buildSymbols() {
  static const char *row1 = "12345678";
  static const char *row2 = "90!@#$%^";
  static const char *row3 = "&*()-_=+";

  for (int i = 0; i < 8; i++) {
    char tmp[2] = {row1[i], 0};
    makeKey(s_kb, 4 + i * 15, 2, 14, 18, tmp, (uintptr_t)(unsigned char)row1[i]);
  }
  for (int i = 0; i < 8; i++) {
    char tmp[2] = {row2[i], 0};
    makeKey(s_kb, 4 + i * 15, 22, 14, 18, tmp, (uintptr_t)(unsigned char)row2[i]);
  }
  for (int i = 0; i < 8; i++) {
    char tmp[2] = {row3[i], 0};
    makeKey(s_kb, 4 + i * 15, 42, 14, 18, tmp, (uintptr_t)(unsigned char)row3[i]);
  }

  makeKey(s_kb, 4, 62, 29, 18, "SPC", ACT_SPACE);
  makeKey(s_kb, 34, 62, 29, 18, "OK", ACT_OK);
  makeKey(s_kb, 64, 62, 14, 18, LV_SYMBOL_BACKSPACE, ACT_DEL);
  makeKey(s_kb, 79, 62, 14, 18, ".", (uintptr_t)'.');
  makeKey(s_kb, 94, 62, 14, 18, ",", (uintptr_t)',');
  makeKey(s_kb, 109, 62, 14, 18, "/", (uintptr_t)'/');
}

static void rebuildKeys() {
  if (!s_kb) return;

  lv_obj_clean(s_kb);
  s_keyCount = s_topCount;   // 键盘键已随 lv_obj_clean 删除，丢弃旧指针

  if (s_page == 0) {
    buildLetters();
    if (s_pageLabel) lv_label_set_text(s_pageLabel, "123");
  } else {
    buildSymbols();
    if (s_pageLabel) lv_label_set_text(s_pageLabel, "abc");
  }

  // 焦点放到字母区第一个键
  lv_obj_t *first = lv_obj_get_child(s_kb, 0);
  if (first) lv_group_focus_obj(first);

  updateHint();
}

// 方向感知导航：按屏幕坐标在当前焦点键的指定方向上选最近的键
// 由 input 的 indev read 回调调用，处于 LVGL 定时器上下文（非 ISR）
static void imeNavigate(int8_t dx, int8_t dy) {
  if (!s_modal || !s_group || s_closing) return;
  if (dx == 0 && dy == 0) return;

  lv_obj_t *cur = lv_group_get_focused(s_group);
  if (!cur) {
    if (s_keyCount > s_topCount) lv_group_focus_obj(s_keys[s_topCount]);
    else if (s_keyCount > 0) lv_group_focus_obj(s_keys[0]);
    return;
  }

  lv_area_t ca;
  lv_obj_get_coords(cur, &ca);
  int32_t ccx = (ca.x1 + ca.x2) / 2;
  int32_t ccy = (ca.y1 + ca.y2) / 2;

  lv_obj_t *best = NULL;
  int32_t bestScore = 0;

  for (uint8_t i = 0; i < s_keyCount; i++) {
    lv_obj_t *o = s_keys[i];
    if (!o || o == cur) continue;
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) continue;

    lv_area_t a;
    lv_obj_get_coords(o, &a);
    int32_t ox = (a.x1 + a.x2) / 2;
    int32_t oy = (a.y1 + a.y2) / 2;

    // 主方向必须为正；次方向距离加权，避免斜向乱跳
    int32_t primary = dx ? (ox - ccx) * dx : (oy - ccy) * dy;
    if (primary <= 0) continue;

    int32_t secondary = dx ? (oy - ccy) : (ox - ccx);
    if (secondary < 0) secondary = -secondary;

    int32_t score = primary + secondary * 2;
    if (!best || score < bestScore) {
      best = o;
      bestScore = score;
    }
  }

  if (best) lv_group_focus_obj(best);
}

bool uiInputIsOpen() {
  return s_modal != NULL;
}

void uiInputOpen(const char *title, const char *initial, uint8_t maxLen,
                 bool password, lv_group_t *parentGroup,
                 UiInputDoneCb cb, void *userData) {
  if (s_modal) return;

  ensureStyles();
  lv_style_set_bg_color(&s_keyFocus, lv_color_hex(uiAccentColor()));

  s_cb = cb;
  s_user = userData;
  s_parent = parentGroup;
  s_password = password;
  s_maxLen = maxLen > 64 ? 64 : maxLen;
  s_page = 0;
  s_shift = false;
  s_finishOk = false;
  s_closing = false;
  s_keyCount = 0;
  s_topCount = 0;

  s_text[0] = 0;
  s_len = 0;
  if (initial && initial[0]) {
    size_t n = strlen(initial);
    if (n > s_maxLen) n = s_maxLen;
    memcpy(s_text, initial, n);
    s_text[n] = 0;
    s_len = (uint8_t)n;
  }

  s_modal = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(s_modal);
  lv_obj_set_size(s_modal, 128, 160);
  lv_obj_set_pos(s_modal, 0, 0);
  lv_obj_set_style_bg_color(s_modal, lv_color_hex(COL_BG), 0);
  lv_obj_set_style_bg_opa(s_modal, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(s_modal, 0, 0);
  lv_obj_set_style_radius(s_modal, 0, 0);
  lv_obj_clear_flag(s_modal, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_move_foreground(s_modal);

  s_group = lv_group_create();
  lv_group_set_wrap(s_group, true);

  // 顶部：翻页、标题、取消
  lv_obj_t *pageKey = makeKey(s_modal, 4, 2, 26, 20, "123", ACT_PAGE);
  s_pageLabel = lv_obj_get_child(pageKey, 0);

  lv_obj_t *titleLbl = lv_label_create(s_modal);
  lv_label_set_text(titleLbl, title ? title : "输入");
  lv_obj_set_style_text_font(titleLbl, &ui_font_16, 0);
  lv_obj_set_style_text_color(titleLbl, lv_color_hex(COL_TEXT), 0);
  lv_obj_align(titleLbl, LV_ALIGN_TOP_MID, 0, 3);

  makeKey(s_modal, 98, 2, 26, 20, "X", ACT_CANCEL);

  s_topCount = s_keyCount;   // 顶部键在重建键盘时保留

  // 输入框
  lv_obj_t *field = lv_obj_create(s_modal);
  lv_obj_remove_style_all(field);
  lv_obj_set_size(field, 116, 24);
  lv_obj_set_pos(field, 6, 28);
  lv_obj_set_style_bg_color(field, lv_color_hex(COL_SURFACE), 0);
  lv_obj_set_style_bg_opa(field, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(field, lv_color_hex(COL_LINE), 0);
  lv_obj_set_style_border_width(field, 1, 0);
  lv_obj_set_style_radius(field, 8, 0);
  lv_obj_set_style_pad_all(field, 0, 0);
  lv_obj_clear_flag(field, LV_OBJ_FLAG_SCROLLABLE);

  s_textLabel = lv_label_create(field);
  lv_obj_set_width(s_textLabel, 108);
  lv_label_set_long_mode(s_textLabel, LV_LABEL_LONG_CLIP);
  lv_obj_set_style_text_font(s_textLabel, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(s_textLabel, lv_color_hex(COL_TEXT), 0);
  lv_obj_align(s_textLabel, LV_ALIGN_LEFT_MID, 2, 0);

  // 键盘容器
  s_kb = lv_obj_create(s_modal);
  lv_obj_remove_style_all(s_kb);
  lv_obj_set_size(s_kb, 128, 80);
  lv_obj_set_pos(s_kb, 0, 54);
  lv_obj_set_style_bg_opa(s_kb, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_all(s_kb, 0, 0);
  lv_obj_clear_flag(s_kb, LV_OBJ_FLAG_SCROLLABLE);

  // 底部提示
  s_hint = lv_label_create(s_modal);
  lv_obj_set_width(s_hint, 128);
  lv_obj_set_style_text_font(s_hint, &ui_font_16, 0);
  lv_obj_set_style_text_color(s_hint, lv_color_hex(COL_MUTED), 0);
  lv_obj_set_style_text_align(s_hint, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(s_hint, LV_ALIGN_TOP_MID, 0, 138);

  imeRefresh();

  inputSetGroup(s_group);
  inputSetNavigationHandler(imeNavigate);
  rebuildKeys();
}
