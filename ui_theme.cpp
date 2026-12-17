#include "ui_common.h"
#include "ui_provision.h"
#include "settings.h"
#include "input.h"

/* ---------------- 主题样式 ---------------- */
static lv_style_t st_focus;
static lv_style_t st_row_focus;
static lv_style_t st_accent_text;
static lv_style_t st_accent_bg;
static lv_style_t st_accent_arc;
static lv_style_transition_dsc_t st_trans;

static const lv_style_prop_t kTransProps[] = {
  LV_STYLE_BG_COLOR,
  LV_STYLE_BORDER_COLOR,
  LV_STYLE_OUTLINE_COLOR,
  LV_STYLE_OUTLINE_WIDTH,
  LV_STYLE_SHADOW_COLOR,
  LV_STYLE_SHADOW_WIDTH,
  (lv_style_prop_t)0
};

static const uint32_t kAccents[4] = {
  0x2DD4BF,  // 青
  0x60A5FA,  // 蓝
  0xFBBF24,  // 琥珀
  0xF472B6   // 粉
};

/* 同一主题在白底上作为“文字色”时用的深色版本：
 * 上面的亮色做描边/填充好看，但直接当文字色对比度不足。 */
static const uint32_t kAccentsText[4] = {
  0x0F766E,  // 青
  0x1D4ED8,  // 蓝
  0xB45309,  // 琥珀
  0xBE185D   // 粉
};

static uint8_t s_accentIdx = 0;

static lv_obj_t *s_toast = NULL;
static lv_obj_t *s_toastLabel = NULL;
static lv_timer_t *s_toastTimer = NULL;

static void themeInit() {
  s_accentIdx = g_cfg.theme;
  lv_color_t accent = lv_color_hex(kAccents[s_accentIdx]);

  lv_style_init(&st_focus);
  lv_style_set_outline_width(&st_focus, 2);
  lv_style_set_outline_pad(&st_focus, 2);
  lv_style_set_outline_color(&st_focus, accent);
  lv_style_set_shadow_width(&st_focus, 7);
  lv_style_set_shadow_spread(&st_focus, 0);
  lv_style_set_shadow_ofs_y(&st_focus, 0);
  lv_style_set_shadow_opa(&st_focus, LV_OPA_30);
  lv_style_set_shadow_color(&st_focus, accent);

  /* 白底上“选中行”用强调色浅底 + 强调色描边，比灰底更清晰 */
  lv_style_init(&st_row_focus);
  lv_style_set_bg_color(&st_row_focus, accent);
  lv_style_set_bg_opa(&st_row_focus, LV_OPA_20);
  lv_style_set_border_width(&st_row_focus, 1);
  lv_style_set_border_color(&st_row_focus, accent);
  lv_style_set_radius(&st_row_focus, UI_R_M);

  lv_style_init(&st_accent_text);
  lv_style_set_text_color(&st_accent_text, lv_color_hex(kAccentsText[s_accentIdx]));

  lv_style_init(&st_accent_bg);
  lv_style_set_bg_color(&st_accent_bg, accent);
  lv_style_set_bg_opa(&st_accent_bg, LV_OPA_COVER);

  lv_style_init(&st_accent_arc);
  lv_style_set_arc_color(&st_accent_arc, accent);

  lv_style_transition_dsc_init(&st_trans, kTransProps, lv_anim_path_ease_out, UI_ANIM_FAST, 0, NULL);
}

void uiSetAccent(uint8_t index) {
  if (index > 3) index = 0;
  s_accentIdx = index;

  lv_color_t accent = lv_color_hex(kAccents[index]);
  lv_style_set_outline_color(&st_focus, accent);
  lv_style_set_shadow_color(&st_focus, accent);
  lv_style_set_bg_color(&st_row_focus, accent);
  lv_style_set_border_color(&st_row_focus, accent);
  lv_style_set_text_color(&st_accent_text, lv_color_hex(kAccentsText[index]));
  lv_style_set_bg_color(&st_accent_bg, accent);
  lv_style_set_arc_color(&st_accent_arc, accent);

  /* 这里改的全部是颜色，不涉及尺寸/布局/图层类型。
   * 早先用 lv_obj_report_style_change() 让 LVGL 遍历整棵对象树刷新样式，
   * 它会重算每个对象的图层类型、把整棵树标记为布局脏、递归给子对象发
   * LV_EVENT_STYLE_CHANGED，在事件/摇杆回调里执行会打断 LVGL 当前的输入
   * 与重绘流程，表现为切完主题后界面卡死。
   * 颜色变化只需要让相关区域重绘一次，重绘时会重新读取样式值。 */
  if (lv_scr_act()) lv_obj_invalidate(lv_scr_act());
  if (lv_layer_top()) lv_obj_invalidate(lv_layer_top());
  if (lv_layer_sys()) lv_obj_invalidate(lv_layer_sys());
}

uint32_t uiAccentColor() {
  return kAccents[s_accentIdx];
}

/* 白底上把强调色当文字色时用这个深色版本 */
uint32_t uiAccentTextColor() {
  return kAccentsText[s_accentIdx];
}

lv_style_t *uiStyleAccentBg() {
  return &st_accent_bg;
}

lv_style_t *uiStyleAccentText() {
  return &st_accent_text;
}

lv_style_t *uiStyleAccentArc() {
  return &st_accent_arc;
}

/* ---------------- 通用组件 ---------------- */
lv_obj_t *uiScreenCreate() {
  lv_obj_t *scr = lv_obj_create(NULL);
  lv_obj_remove_style_all(scr);
  /* 白底：用纯色而不是渐变，128x160 上渐变更容易出现色带 */
  lv_obj_set_style_bg_color(scr, lv_color_hex(COL_BG), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_set_style_text_font(scr, UI_FONT_BODY, 0);
  lv_obj_set_style_text_color(scr, lv_color_hex(COL_TEXT), 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  return scr;
}

lv_obj_t *uiContent(lv_obj_t *scr, bool scrollY) {
  lv_obj_t *c = lv_obj_create(scr);
  lv_obj_remove_style_all(c);
  lv_obj_set_size(c, LV_PCT(100), 136);
  lv_obj_set_pos(c, 0, UI_TOP_H);
  lv_obj_set_style_pad_all(c, UI_SP_M, 0);
  lv_obj_set_style_bg_opa(c, LV_OPA_TRANSP, 0);
  lv_obj_set_scrollbar_mode(c, LV_SCROLLBAR_MODE_OFF);

  if (scrollY) {
    lv_obj_set_scroll_dir(c, LV_DIR_VER);
    lv_obj_set_scroll_snap_y(c, LV_SCROLL_SNAP_NONE);
    lv_obj_set_style_anim_time(c, UI_ANIM_SLOW, 0);
  } else {
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
  }
  return c;
}

static void backCb(lv_event_t *e) {
  UiScreen *target = (UiScreen *)lv_event_get_user_data(e);
  if (target) uiNav(target, LV_SCR_LOAD_ANIM_MOVE_RIGHT);
}

lv_obj_t *uiTopBar(UiScreen *ctx, const char *title, UiScreen *backTo) {
  lv_obj_t *bar = lv_obj_create(ctx->scr);
  lv_obj_remove_style_all(bar);
  lv_obj_set_size(bar, LV_PCT(100), UI_TOP_H);
  lv_obj_set_pos(bar, 0, 0);
  lv_obj_set_style_bg_color(bar, lv_color_hex(COL_BG), 0);
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
  lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_border_width(bar, 1, 0);
  lv_obj_set_style_border_color(bar, lv_color_hex(COL_LINE), 0);
  lv_obj_set_style_pad_hor(bar, UI_SP_M, 0);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(bar, LV_OBJ_FLAG_OVERFLOW_VISIBLE);

  if (backTo) {
    lv_obj_t *btn = lv_obj_create(bar);
    lv_obj_remove_style_all(btn);
    lv_obj_set_size(btn, 26, 20);
    lv_obj_set_style_bg_color(btn, lv_color_hex(COL_SURFACE2), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(COL_LINE), 0);
    lv_obj_set_style_radius(btn, 7, 0);
    lv_obj_align(btn, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_add_event_cb(btn, backCb, LV_EVENT_CLICKED, backTo);
    uiFocusable(btn, ctx->group);

    lv_obj_t *icon = uiLabel(btn, LV_SYMBOL_LEFT, UI_FONT_ICON, COL_TEXT);
    lv_obj_center(icon);
  }

  lv_obj_t *lbl = uiLabel(bar, title, UI_FONT_BODY, COL_TEXT);
  /* 无返回键的页面（配网引导）标题贴左，避免出现空槽 */
  lv_obj_align(lbl, LV_ALIGN_LEFT_MID, backTo ? 32 : 0, 0);

  lv_obj_t *dot = lv_obj_create(bar);
  lv_obj_remove_style_all(dot);
  lv_obj_set_size(dot, 5, 5);
  lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_add_style(dot, uiStyleAccentBg(), 0);
  lv_obj_align(dot, LV_ALIGN_RIGHT_MID, 0, 0);
  lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE);

  return bar;
}

lv_obj_t *uiCard(lv_obj_t *parent, int w, int h) {
  lv_obj_t *card = lv_obj_create(parent);
  lv_obj_remove_style_all(card);
  lv_obj_set_size(card, w, h);
  lv_obj_set_style_bg_color(card, lv_color_hex(COL_SURFACE), 0);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(card, UI_R_L, 0);
  lv_obj_set_style_border_width(card, 1, 0);
  lv_obj_set_style_border_color(card, lv_color_hex(COL_LINE), 0);
  lv_obj_set_style_pad_all(card, UI_SP_M, 0);
  /* 白底卡片靠极浅投影撑出层级，几乎不增加重绘量 */
  lv_obj_set_style_shadow_width(card, 8, 0);
  lv_obj_set_style_shadow_ofs_y(card, 1, 0);
  lv_obj_set_style_shadow_opa(card, LV_OPA_10, 0);
  lv_obj_set_style_shadow_color(card, lv_color_hex(COL_TEXT), 0);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
  return card;
}

lv_obj_t *uiLabel(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color) {
  lv_obj_t *lbl = lv_label_create(parent);
  lv_label_set_text(lbl, text);
  lv_obj_set_style_text_font(lbl, font, 0);
  lv_obj_set_style_text_color(lbl, lv_color_hex(color), 0);
  return lbl;
}

lv_obj_t *uiAccentLabel(lv_obj_t *parent, const char *text, const lv_font_t *font) {
  lv_obj_t *lbl = lv_label_create(parent);
  lv_label_set_text(lbl, text);
  lv_obj_set_style_text_font(lbl, font, 0);
  lv_obj_add_style(lbl, uiStyleAccentText(), 0);
  return lbl;
}

void uiFocusable(lv_obj_t *obj, lv_group_t *group) {
  lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(obj, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
  /* 必须清掉默认的 SCROLLABLE：LVGL 8 的编码器输入在长按时会把
   * “可编辑或可滚动”的对象当作编辑目标，调用 lv_group_set_editing()
   * 进入编辑模式。一旦进入编辑模式，摇杆方向会被转成 LV_KEY_LEFT/RIGHT
   * 发给当前对象，而不再移动焦点，表现为焦点框卡死、只能复位。
   * 焦点对象本身都不需要滚动，滚动交给父容器。 */
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_style(obj, &st_focus, LV_STATE_FOCUSED);
  lv_obj_set_style_transition(obj, &st_trans, 0);
  if (group) lv_group_add_obj(group, obj);
}

void uiRowFocusable(lv_obj_t *obj, lv_group_t *group) {
  lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(obj, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_style(obj, &st_row_focus, LV_STATE_FOCUSED);
  lv_obj_set_style_transition(obj, &st_trans, 0);
  if (group) lv_group_add_obj(group, obj);
}

lv_obj_t *uiButton(lv_obj_t *parent, lv_group_t *group, const char *text,
                   int w, int h, lv_event_cb_t cb, void *userData) {
  lv_obj_t *btn = lv_obj_create(parent);
  lv_obj_remove_style_all(btn);
  lv_obj_set_size(btn, w, h);
  lv_obj_set_style_bg_color(btn, lv_color_hex(COL_SURFACE2), 0);
  lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(btn, lv_color_hex(COL_LINE), LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn, UI_R_M, 0);
  lv_obj_set_style_border_width(btn, 1, 0);
  lv_obj_set_style_border_color(btn, lv_color_hex(COL_LINE), 0);
  lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *lbl = uiLabel(btn, text, UI_FONT_BODY, COL_TEXT);
  lv_obj_center(lbl);

  if (cb) lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, userData);
  uiFocusable(btn, group);
  return btn;
}

lv_obj_t *uiRow(lv_obj_t *parent, lv_group_t *group, const char *left, const char *right,
                lv_event_cb_t cb, void *userData) {
  lv_obj_t *row = lv_obj_create(parent);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, LV_PCT(100), UI_ROW_H);
  lv_obj_set_style_bg_color(row, lv_color_hex(COL_SURFACE), 0);
  lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(row, lv_color_hex(COL_SURFACE2), LV_STATE_PRESSED);
  lv_obj_set_style_radius(row, UI_R_M, 0);
  lv_obj_set_style_border_width(row, 1, 0);
  lv_obj_set_style_border_color(row, lv_color_hex(COL_LINE), 0);
  lv_obj_set_style_pad_hor(row, UI_SP_M, 0);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *l = uiLabel(row, left, UI_FONT_BODY, COL_TEXT);
  lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);

  if (right) {
    lv_obj_t *r = uiLabel(row, right, UI_FONT_BODY, COL_MUTED);
    lv_obj_align(r, LV_ALIGN_RIGHT_MID, 0, 0);
  } else if (cb) {
    /* 可点击但无右侧数值的行，补一个箭头做“可进入”提示
     * （热门 LVGL 列表 UI 的通用做法，成本只有一个 8px 图标） */
    lv_obj_t *chev = uiLabel(row, LV_SYMBOL_RIGHT, UI_FONT_ICON, COL_MUTED);
    lv_obj_align(chev, LV_ALIGN_RIGHT_MID, 0, 0);
  }

  if (cb) lv_obj_add_event_cb(row, cb, LV_EVENT_CLICKED, userData);
  if (group) uiRowFocusable(row, group);
  return row;
}

lv_obj_t *uiInfoRow(lv_obj_t *parent, lv_group_t *group, const char *key, lv_obj_t **valueOut) {
  lv_obj_t *row = lv_obj_create(parent);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, LV_PCT(100), UI_ROW_H_S);
  lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_hor(row, UI_SP_XS, 0);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *l = uiLabel(row, key, UI_FONT_BODY, COL_MUTED);
  lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);

  lv_obj_t *v = uiLabel(row, "--", UI_FONT_BODY, COL_TEXT);
  lv_obj_align(v, LV_ALIGN_RIGHT_MID, 0, 0);
  if (valueOut) *valueOut = v;

  uiRowFocusable(row, group);
  return row;
}

/* ---------------- Toast ---------------- */
static void toastOpacityCb(void *var, int32_t value) {
  lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)value, 0);
}

static void toastHideReady(lv_anim_t *a) {
  LV_UNUSED(a);
  lv_obj_add_flag(s_toast, LV_OBJ_FLAG_HIDDEN);
}

static void toastTimerCb(lv_timer_t *t) {
  lv_timer_del(t);
  s_toastTimer = NULL;

  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, s_toast);
  lv_anim_set_exec_cb(&a, toastOpacityCb);
  lv_anim_set_values(&a, 255, 0);
  lv_anim_set_time(&a, UI_ANIM_MID);
  lv_anim_set_ready_cb(&a, toastHideReady);
  lv_anim_start(&a);
}

static void toastCreate() {
  s_toast = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(s_toast);
  lv_obj_set_size(s_toast, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_style_max_width(s_toast, 122, 0);
  lv_obj_set_style_bg_color(s_toast, lv_color_hex(COL_TOAST), 0);
  lv_obj_set_style_bg_opa(s_toast, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(s_toast, UI_R_L, 0);
  lv_obj_set_style_border_width(s_toast, 0, 0);
  lv_obj_set_style_pad_all(s_toast, UI_SP_M, 0);
  lv_obj_set_style_shadow_width(s_toast, 12, 0);
  lv_obj_set_style_shadow_opa(s_toast, LV_OPA_30, 0);
  lv_obj_set_style_shadow_color(s_toast, lv_color_hex(COL_SCRIM), 0);
  lv_obj_clear_flag(s_toast, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(s_toast, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_align(s_toast, LV_ALIGN_BOTTOM_MID, 0, -UI_SP_L);
  lv_obj_add_flag(s_toast, LV_OBJ_FLAG_HIDDEN);

  s_toastLabel = uiLabel(s_toast, "", UI_FONT_BODY, COL_ON_DARK);
  lv_obj_set_width(s_toastLabel, LV_SIZE_CONTENT);
  lv_obj_set_style_text_align(s_toastLabel, LV_TEXT_ALIGN_CENTER, 0);
}

void uiToast(const char *text) {
  if (!s_toast) toastCreate();

  lv_label_set_text(s_toastLabel, text);
  lv_obj_align(s_toast, LV_ALIGN_BOTTOM_MID, 0, -UI_SP_L);
  lv_obj_clear_flag(s_toast, LV_OBJ_FLAG_HIDDEN);

  lv_anim_del(s_toast, toastOpacityCb);
  lv_obj_set_style_opa(s_toast, 0, 0);

  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, s_toast);
  lv_anim_set_exec_cb(&a, toastOpacityCb);
  lv_anim_set_values(&a, 0, 255);
  lv_anim_set_time(&a, UI_ANIM_FAST);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);

  if (s_toastTimer) lv_timer_del(s_toastTimer);
  s_toastTimer = lv_timer_create(toastTimerCb, 1700, NULL);
}

/* ---------------- 可复用弹层/菜单/信息面板 ---------------- */
typedef struct {
  lv_obj_t *scrim;
  lv_obj_t *card;
  lv_group_t *group;
  lv_group_t *parent;
  lv_obj_t *prevFocus;
  uint32_t gen;
} UiOverlay;

static UiOverlay s_ov = {NULL, NULL, NULL, NULL, NULL, 0};

/* 关闭弹层时要执行的动作，全部通过 lv_async_call 延后，避免在按钮回调内删对象 */
typedef struct {
  uint32_t gen;
  bool menu;
  uint8_t idx;
  UiDialogActionCb cb;
  UiMenuActionCb mcb;
  void *ud;
} UiPending;

static UiPending s_pending;
static bool s_pendingActive = false;

static UiDialogActionCb s_btnCb[2];
static void *s_btnUd[2];
static UiMenuActionCb s_menuCb = NULL;
static void *s_menuUd = NULL;

static void overlayDestroy() {
  if (!s_ov.scrim) return;

  if (s_ov.parent) inputSetGroup(s_ov.parent);
  if (s_ov.prevFocus && s_ov.parent && lv_obj_is_valid(s_ov.prevFocus)) {
    lv_group_focus_obj(s_ov.prevFocus);
  }

  /* 先删对象再删 group：对象析构时会从 group 移除，避免 group 先释放造成悬空 */
  lv_obj_del(s_ov.scrim);
  s_ov.scrim = NULL;

  if (s_ov.group) {
    lv_group_del(s_ov.group);
    s_ov.group = NULL;
  }
  s_ov.card = NULL;
  s_ov.parent = NULL;
  s_ov.prevFocus = NULL;
  s_btnCb[0] = s_btnCb[1] = NULL;
  s_btnUd[0] = s_btnUd[1] = NULL;
  s_menuCb = NULL;
  s_menuUd = NULL;
}

static lv_obj_t *overlayBegin(lv_group_t *parent) {
  if (s_ov.scrim) overlayDestroy();
  if (!parent) parent = uiHome.group;

  s_ov.gen++;
  s_ov.parent = parent;
  s_ov.prevFocus = lv_group_get_focused(parent);

  s_ov.scrim = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(s_ov.scrim);
  lv_obj_set_size(s_ov.scrim, LV_PCT(100), LV_PCT(100));
  lv_obj_set_pos(s_ov.scrim, 0, 0);
  lv_obj_set_style_bg_color(s_ov.scrim, lv_color_hex(COL_SCRIM), 0);
  lv_obj_set_style_bg_opa(s_ov.scrim, LV_OPA_50, 0);
  lv_obj_clear_flag(s_ov.scrim, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(s_ov.scrim, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_move_foreground(s_ov.scrim);

  s_ov.group = lv_group_create();
  lv_group_set_wrap(s_ov.group, true);
  inputSetGroup(s_ov.group);
  return s_ov.scrim;
}

static void overlayPendingCb(void *arg) {
  LV_UNUSED(arg);
  if (!s_pendingActive) return;
  s_pendingActive = false;

  UiPending p = s_pending;
  if (!s_ov.scrim || p.gen != s_ov.gen) return;

  overlayDestroy();

  if (p.menu) {
    if (p.mcb) p.mcb(p.idx, p.ud);
  } else if (p.cb) {
    p.cb(p.ud);
  }
}

static void overlaySchedule(UiDialogActionCb cb, void *ud) {
  if (!s_ov.scrim) {
    if (cb) cb(ud);
    return;
  }
  if (s_pendingActive) return;

  s_pending.gen = s_ov.gen;
  s_pending.menu = false;
  s_pending.idx = 0;
  s_pending.cb = cb;
  s_pending.mcb = NULL;
  s_pending.ud = ud;
  s_pendingActive = true;
  lv_async_call(overlayPendingCb, NULL);
}

static void overlayScheduleMenu(UiMenuActionCb cb, uint8_t idx, void *ud) {
  if (!s_ov.scrim) {
    if (cb) cb(idx, ud);
    return;
  }
  if (s_pendingActive) return;

  s_pending.gen = s_ov.gen;
  s_pending.menu = true;
  s_pending.idx = idx;
  s_pending.cb = NULL;
  s_pending.mcb = cb;
  s_pending.ud = ud;
  s_pendingActive = true;
  lv_async_call(overlayPendingCb, NULL);
}

bool uiOverlayIsOpen() {
  return s_ov.scrim != NULL;
}

void uiOverlayClose() {
  overlaySchedule(NULL, NULL);
}

static void dialogBtnEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  uintptr_t idx = (uintptr_t)lv_event_get_user_data(e);
  if (idx > 1) return;
  overlaySchedule(s_btnCb[idx], s_btnUd[idx]);
}

static void menuItemEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  uint8_t idx = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
  overlayScheduleMenu(s_menuCb, idx, s_menuUd);
}

static lv_obj_t *overlayCard(lv_obj_t *scrim, int w, int h) {
  lv_obj_t *card = lv_obj_create(scrim);
  lv_obj_remove_style_all(card);
  lv_obj_set_size(card, w, h);
  lv_obj_set_style_bg_color(card, lv_color_hex(COL_SURFACE), 0);
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(card, UI_R_XL, 0);
  lv_obj_set_style_border_width(card, 1, 0);
  lv_obj_set_style_border_color(card, lv_color_hex(COL_LINE), 0);
  lv_obj_set_style_pad_all(card, UI_SP_M, 0);
  lv_obj_set_style_shadow_width(card, 16, 0);
  lv_obj_set_style_shadow_opa(card, LV_OPA_40, 0);
  lv_obj_set_style_shadow_color(card, lv_color_hex(COL_SCRIM), 0);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_center(card);
  s_ov.card = card;
  return card;
}

void uiDialogOpen(const char *title, const char *body,
                  const char *btn1, UiDialogActionCb cb1, void *ud1,
                  const char *btn2, UiDialogActionCb cb2, void *ud2,
                  lv_group_t *parentGroup) {
  lv_obj_t *scrim = overlayBegin(parentGroup);
  lv_obj_t *card = overlayCard(scrim, UI_DLG_W, 60);
  lv_obj_set_height(card, LV_SIZE_CONTENT);
  lv_obj_set_style_max_height(card, 150, 0);
  lv_obj_set_style_pad_row(card, UI_SP_S, 0);
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

  if (title && title[0]) {
    lv_obj_t *t = uiLabel(card, title, UI_FONT_BODY, COL_TEXT);
    lv_obj_set_width(t, LV_PCT(100));
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
  }

  if (body && body[0]) {
    lv_obj_t *b = uiLabel(card, body, UI_FONT_BODY, COL_MUTED);
    lv_obj_set_width(b, LV_PCT(100));
    lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(b, LV_TEXT_ALIGN_CENTER, 0);
  }

  if (!btn1 || !btn1[0]) return;

  lv_obj_t *bar = lv_obj_create(card);
  lv_obj_remove_style_all(bar);
  lv_obj_set_size(bar, LV_PCT(100), UI_BTN_H);
  lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, 0);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(bar, UI_SP_M, 0);

  int bw = (btn2 && btn2[0]) ? 48 : 84;
  lv_obj_t *b1 = uiButton(bar, s_ov.group, btn1, bw, UI_BTN_H, dialogBtnEvent, (void *)(uintptr_t)0);
  s_btnCb[0] = cb1;
  s_btnUd[0] = ud1;

  if (btn2 && btn2[0]) {
    uiButton(bar, s_ov.group, btn2, bw, UI_BTN_H, dialogBtnEvent, (void *)(uintptr_t)1);
    s_btnCb[1] = cb2;
    s_btnUd[1] = ud2;
  }

  lv_group_focus_obj(b1);
}

void uiMenuOpen(const char *title, const char *const *items, uint8_t count,
                UiMenuActionCb cb, void *userData, lv_group_t *parentGroup) {
  lv_obj_t *scrim = overlayBegin(parentGroup);
  /* 120 宽："关闭配网热点" 6 个汉字在行内边距后仍不裁切 */
  lv_obj_t *card = overlayCard(scrim, 120, 60);
  lv_obj_set_height(card, LV_SIZE_CONTENT);
  lv_obj_set_style_max_height(card, 152, 0);
  lv_obj_set_style_pad_all(card, UI_SP_S, 0);
  lv_obj_set_style_pad_row(card, UI_SP_XS, 0);
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

  lv_obj_t *t = uiLabel(card, title, UI_FONT_BODY, COL_TEXT);
  lv_obj_set_width(t, LV_PCT(100));
  lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);

  s_menuCb = cb;
  s_menuUd = userData;

  lv_obj_t *first = NULL;
  for (uint8_t i = 0; i < count; i++) {
    lv_obj_t *row = uiRow(card, s_ov.group, items[i], NULL, menuItemEvent, (void *)(uintptr_t)i);
    if (!first) first = row;
  }

  if (first) lv_group_focus_obj(first);
}

static bool textHasCjk(const char *s) {
  if (!s) return false;
  for (; *s; s++) {
    if ((uint8_t)*s >= 0x80) return true;
  }
  return false;
}

void uiDialogOpenInfo(const char *title, const char *const *keys,
                      const char *const *values, uint8_t count,
                      lv_group_t *parentGroup) {
  lv_obj_t *scrim = overlayBegin(parentGroup);
  lv_obj_t *card = overlayCard(scrim, 124, 156);
  lv_obj_set_style_pad_all(card, UI_SP_S, 0);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *t = uiAccentLabel(card, title, UI_FONT_BODY);
  lv_obj_set_pos(t, 0, 0);
  lv_obj_set_width(t, LV_PCT(100));

  lv_obj_t *list = lv_obj_create(card);
  lv_obj_remove_style_all(list);
  lv_obj_set_pos(list, 0, 22);
  lv_obj_set_size(list, LV_PCT(100), 100);
  lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_all(list, 0, 0);
  lv_obj_set_style_pad_row(list, 0, 0);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_anim_time(list, UI_ANIM_SLOW, 0);

  lv_obj_t *firstRow = NULL;
  for (uint8_t i = 0; i < count; i++) {
    /* 键值上下两行，值独占整行宽度，保证 IP/MAC 不被截断 */
    lv_obj_t *row = lv_obj_create(list);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_PCT(100), 38);
    lv_obj_set_style_pad_hor(row, UI_SP_XS, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *k = uiLabel(row, keys[i], UI_FONT_BODY, COL_MUTED);
    lv_obj_set_pos(k, 0, 0);
    lv_obj_set_width(k, LV_PCT(100));

    bool cjk = textHasCjk(values[i]);
    lv_obj_t *v = uiLabel(row, values[i], cjk ? UI_FONT_BODY : UI_FONT_NUM, COL_TEXT);
    lv_obj_set_pos(v, 0, 19);
    lv_obj_set_width(v, LV_PCT(100));
    lv_label_set_long_mode(v, LV_LABEL_LONG_SCROLL_CIRCULAR);
    if (!cjk) lv_obj_set_style_text_letter_space(v, -1, 0);

    uiRowFocusable(row, s_ov.group);
    if (!firstRow) firstRow = row;
  }

  lv_obj_t *back = uiButton(card, s_ov.group, "返回", 100, 20, dialogBtnEvent, (void *)(uintptr_t)0);
  lv_obj_align(back, LV_ALIGN_BOTTOM_MID, 0, 0);
  s_btnCb[0] = NULL;
  s_btnUd[0] = NULL;

  if (firstRow) lv_group_focus_obj(firstRow);
  else lv_group_focus_obj(back);
}

/* ---------------- 页面切换 ---------------- */
void uiNav(UiScreen *target, lv_scr_load_anim_t anim) {
  if (!target || !target->scr) return;
  if (lv_scr_act() == target->scr) return;

  /* 离开当前页面前先清掉方向导航回调（主页九宫格 / 贪吃蛇会注册自己的），
   * 避免上一页的导航处理器在新页面继续截获摇杆方向。 */
  inputClearNavigationHandler();

  if (target->onShow) target->onShow();
  inputSetGroup(target->group);
  /* 每次进页面都强制退出编辑模式：
   * 万一上一页有对象让编码器进入编辑状态，这里会把焦点导航恢复成
   * “移动焦点”而不是“把方向键发给对象”，避免整页卡死。 */
  if (target->group) lv_group_set_editing(target->group, false);
  if (target->first) lv_group_focus_obj(target->first);

  lv_scr_load_anim(target->scr, anim, UI_ANIM_MS, 0, false);
}

void uiGoHome() {
  uiNav(&uiHome, LV_SCR_LOAD_ANIM_MOVE_RIGHT);
}

/* ---------------- 初始化 ---------------- */
static void uiTickCb(lv_timer_t *t) {
  LV_UNUSED(t);

  uiHomeTick();
  if (lv_scr_act() == uiClock.scr) uiClockTick();
  if (lv_scr_act() == uiWifi.scr) uiWifiRefresh();

  if (g_brightnessDirty) {
    g_brightnessDirty = false;
    if (lv_scr_act() == uiBright.scr) uiBrightRefresh();
  }
}

void uiInit() {
  themeInit();

  uiHomeCreate();
  uiBrightCreate();
  uiWifiCreate();
  uiClockCreate();
  uiStopwatchCreate();
  uiSettingsCreate();
  uiInfoCreate();
  uiGameCreate();
  uiDiceCreate();
  uiOtaCreate();
  uiWeatherCreate();
  uiBrickCreate();
  uiFlappyCreate();
  uiProvisionCreate();
  uiSplashCreate();

  lv_timer_create(uiTickCb, 1000, NULL);
}
