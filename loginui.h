#ifndef SINGULARITY_LOGINUI_H
#define SINGULARITY_LOGINUI_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <cairo/cairo.h>
#include <wayland-client.h>

cairo_surface_t *loginui_load_wallpaper(const char *path, int target_w);
/* The wallpaper of a desktop where none was chosen, NULL when it is not installed. */
const char *loginui_default_wallpaper(void);
cairo_surface_t *loginui_load_avatar(const char *path, int size);
cairo_surface_t *loginui_load_image(const char *path, int max_w, int max_h);

typedef struct {
    double r, g, b, a;
} LoginUiColor;

typedef struct {
    LoginUiColor accent, accent_fg, text, dim, error;
    LoginUiColor surface, border, card, field, focus;
    LoginUiColor panel, panel_border, key, key_special, key_pressed;
} LoginUiStyle;

const LoginUiStyle *loginui_style(void);
void loginui_set_color(cairo_t *cr, LoginUiColor color);
bool loginui_caret_tick(void);
int loginui_caret_timeout(int fallback);
int loginui_password_chars(const char *text, size_t len);
void loginui_surface(cairo_t *cr, double x, double y, double w, double h, double radius);

struct loginui_buffer {
    void *data;
    size_t size;
    struct wl_buffer *wl_buffer;
    uint32_t width, height;
    bool pooled;
    bool busy;
};
struct loginui_buffer *loginui_create_buffer(struct wl_shm *shm,
                                             uint32_t w, uint32_t h,
                                             cairo_t **cr_out);
struct loginui_buffer *loginui_pool_buffer(struct wl_shm *shm, struct loginui_buffer **slots, int n,
                                           uint32_t w, uint32_t h, cairo_t **cr_out);
void loginui_pool_release(struct loginui_buffer **slots, int n);

struct xkb_keymap;

typedef enum {
    LOGINUI_KEYPAD_LETTERS,
    LOGINUI_KEYPAD_SYMBOLS,
    LOGINUI_KEYPAD_DIGITS,
} LoginUiKeypadPage;

typedef enum {
    LOGINUI_KEYPAD_NONE,
    LOGINUI_KEYPAD_TEXT,
    LOGINUI_KEYPAD_BACKSPACE,
    LOGINUI_KEYPAD_ENTER,
} LoginUiKeypadAction;

#define LOGINUI_KEYPAD_LETTERS_MAX 26
#define LOGINUI_KEYPAD_SYMBOLS_MAX 96
#define LOGINUI_KEYPAD_KEYS_MAX 48

typedef struct {
    int kind;
    char text[8];
    double weight;
    double x, y, w, h;
} LoginUiKey;

typedef struct {
    LoginUiKeypadPage page;
    bool shift;
    bool caps;
    int symbol_page;
    int pressed;
    char letters[LOGINUI_KEYPAD_LETTERS_MAX][2][8];
    char symbols[LOGINUI_KEYPAD_SYMBOLS_MAX][8];
    int n_symbols;
    LoginUiKey keys[LOGINUI_KEYPAD_KEYS_MAX];
    int n_keys;
} LoginUiKeypad;

void loginui_keypad_init(LoginUiKeypad *k, struct xkb_keymap *keymap, LoginUiKeypadPage page);
void loginui_keypad_set_keymap(LoginUiKeypad *k, struct xkb_keymap *keymap);
void loginui_keypad_set_page(LoginUiKeypad *k, LoginUiKeypadPage page);
double loginui_keypad_height(const LoginUiKeypad *k);
void loginui_keypad_render(cairo_t *cr, LoginUiKeypad *k, double x, double y, double w);
int loginui_keypad_key_at(const LoginUiKeypad *k, double x, double y);
LoginUiKeypadAction loginui_keypad_activate(LoginUiKeypad *k, int key, char *text, size_t size);

bool loginui_compact(int width, int height);

typedef struct {
    double x, y, w, h;
} LoginUiRect;

typedef enum {
    LOGINUI_ACCESS_READER,
    LOGINUI_ACCESS_CONTRAST,
    LOGINUI_ACCESS_TEXT,
    LOGINUI_ACCESS_ZOOM,
    LOGINUI_ACCESS_INVERT,
    LOGINUI_ACCESS_MOTION,
    LOGINUI_ACCESS_KEYBOARD,
    LOGINUI_ACCESS_STICKY,
    LOGINUI_ACCESS_SLOW,
    LOGINUI_ACCESS_BOUNCE,
    LOGINUI_ACCESS_MOUSE,
    LOGINUI_ACCESS_DWELL,
    LOGINUI_ACCESS_COUNT,
} LoginUiAccessOption;

typedef enum {
    LOGINUI_ACCESS_KEY_IGNORED,
    LOGINUI_ACCESS_KEY_USED,
    LOGINUI_ACCESS_KEY_TOGGLE,
    LOGINUI_ACCESS_KEY_CLOSED,
} LoginUiAccessKey;

typedef struct {
    bool on[LOGINUI_ACCESS_COUNT];
    bool open;
    int focus;
    LoginUiRect row[LOGINUI_ACCESS_COUNT];
    LoginUiRect panel;
} LoginUiAccess;

/* The options of the login screen, kept beside the file named by LABWC_ACCESS_RC. */
void loginui_access_load(LoginUiAccess *a);
void loginui_access_save(const LoginUiAccess *a);
char *loginui_access_rc(const LoginUiAccess *a);
/* The same options in the settings of the user that is logged in. */
void loginui_access_load_desktop(LoginUiAccess *a);
void loginui_access_save_desktop(const LoginUiAccess *a, LoginUiAccessOption option);
double loginui_access_scale(const LoginUiAccess *a);
const char *loginui_access_label(LoginUiAccessOption option);
bool loginui_access_toggle(LoginUiAccess *a, int option);
void loginui_access_open(LoginUiAccess *a, bool open, bool from_keyboard);
void loginui_access_say(const LoginUiAccess *a, const char *text);
void loginui_access_say_option(const LoginUiAccess *a, int option);
int loginui_access_shortcut(uint32_t sym, bool logo, bool alt);
LoginUiAccessKey loginui_access_key(LoginUiAccess *a, uint32_t sym, bool shift, int *option);
void loginui_access_render(cairo_t *cr, LoginUiAccess *a, double right, double top, double width, double height);
int loginui_access_option_at(const LoginUiAccess *a, double x, double y);
bool loginui_access_contains(const LoginUiAccess *a, double x, double y);
void loginui_access_glyph(cairo_t *cr, double cx, double cy, double r, LoginUiColor color);
void loginui_access_focus_ring(cairo_t *cr, double x, double y, double w, double h, double radius);

typedef enum {
    LOGINUI_GESTURE_NONE,
    LOGINUI_GESTURE_REDRAW,
    LOGINUI_GESTURE_TAP,
    LOGINUI_GESTURE_KEY,
} LoginUiGestureEvent;

typedef struct {
    double cover, cover_from, cover_target, cover_t0;
    bool pressing, swiped, dragging;
    double press_y, last_y, last_dy, drag_base;
    double last_input;
    int32_t touch_id;
    double touch_x, touch_y;
} LoginUiGesture;

void loginui_gesture_init(LoginUiGesture *g);
bool loginui_gesture_covered(const LoginUiGesture *g, bool keypad_shown);
bool loginui_gesture_set_cover(LoginUiGesture *g, double target, double now);
bool loginui_gesture_animating(const LoginUiGesture *g);
bool loginui_gesture_tick(LoginUiGesture *g, double now);
bool loginui_gesture_idle(const LoginUiGesture *g, bool keypad_shown, double now, double timeout);
int loginui_gesture_idle_timeout(const LoginUiGesture *g, bool keypad_shown, double now, double timeout);
int loginui_next_wakeup(const LoginUiGesture *g, bool keypad_shown, bool idle_armed, double now, double idle_timeout);
LoginUiGestureEvent loginui_gesture_press(LoginUiGesture *g, LoginUiKeypad *kp, bool keypad_shown,
                                          double x, double y, double now);
LoginUiGestureEvent loginui_gesture_motion(LoginUiGesture *g, LoginUiKeypad *kp, bool keypad_shown,
                                           double x, double y, double height, double now);
LoginUiGestureEvent loginui_gesture_release(LoginUiGesture *g, LoginUiKeypad *kp, bool keypad_shown,
                                            double x, double y, double now, int *key);
bool loginui_gesture_cancel(LoginUiGesture *g, LoginUiKeypad *kp);


#define LOGINUI_PATTERN_MAX 9

typedef struct {
    int path[LOGINUI_PATTERN_MAX];
    int n;
    bool tracking;
    bool error;
    bool laid_out;
    double finger_x, finger_y;
    double cx[9], cy[9], radius;
    double link_x, link_y, link_w, link_h;
} LoginUiPattern;

void loginui_pattern_reset(LoginUiPattern *p);
double loginui_pattern_height(double width);
void loginui_pattern_render(cairo_t *cr, LoginUiPattern *p, const char *fallback,
                            double x, double y, double w);
bool loginui_pattern_press(LoginUiPattern *p, double x, double y);
bool loginui_pattern_motion(LoginUiPattern *p, double x, double y);
void loginui_pattern_arm(LoginUiPattern *p, double x, double y);
size_t loginui_pattern_release(LoginUiPattern *p, char *out, size_t size);
bool loginui_pattern_link_at(const LoginUiPattern *p, double x, double y);

typedef struct {
    int width, height;
    const char *username;
    const char *time_str;
    const char *date_str;
    cairo_surface_t *avatar;
    cairo_surface_t *background;
    int password_dots;
    const char *status_text;
    bool status_error;
    const char *auth_label; /* field label + placeholder; NULL -> "Password" */
    const char *auth_hint;
    cairo_surface_t *background_sharp;
    double sharpness;
    double clock_dy;
    double card_dx;
    double content_fade;
    double cover;
    LoginUiKeypad *keypad;
    LoginUiPattern *pattern;
    const char *pattern_fallback;
    bool field_unfocused;
} LoginUiState;

/* align: 0 left, 1 centre, 2 right. */
void loginui_render(cairo_t *cr, const LoginUiState *st,
                    double *card_x, double *card_y, double *card_w, double *card_h);
void loginui_render_splash(cairo_t *cr, int width, int height,
                           cairo_surface_t *bg, cairo_surface_t *logo,
                           double phase);
#define LOGINUI_BRAND_RED 0.0
#define LOGINUI_BRAND_GREEN 0.0
#define LOGINUI_BRAND_BLUE 0.0
#define LOGINUI_BRAND_LOGO_SIZE 256
#define LOGINUI_BRAND_LOGO_PATH "/usr/share/singularity/splash-logo.png"
#define LOGINUI_MOTION_SMALL_MS 140
#define LOGINUI_MOTION_SCENE_MS 600

cairo_surface_t *loginui_load_brand_logo(void);
void loginui_render_brand(cairo_t *cr, int width, int height,
                          cairo_surface_t *logo, double track_alpha,
                          double phase);
bool loginui_reduced_motion(void);

typedef struct {
    double logo_x, logo_y, logo_size;
    double bar_x, bar_y, bar_w, bar_h;
} LoginUiBrandLayout;

#define LOGINUI_PROGRESS_PATH "/run/boot-progress"

void loginui_brand_layout(double width, double height, double scale,
                          LoginUiBrandLayout *out);
void loginui_render_brand_progress(cairo_t *cr, int width, int height,
                                   double scale, cairo_surface_t *logo,
                                   double progress, double bar_alpha);
double loginui_progress_curve(double from, double to, double elapsed,
                              double tau);
bool loginui_progress_read(const char *path, double *value);
void loginui_progress_write(const char *path, double value);
const char *loginui_gpu_notice(const char *sysfs);
void loginui_brand_notice_box(cairo_t *cr, double width, double height, double scale,
                              const char *text, double *x, double *y, double *w, double *h);
void loginui_render_brand_notice(cairo_t *cr, int width, int height, double scale,
                                 const char *text, double alpha);
#define LOGINUI_CHANNEL_PATH "/var/lib/sinty/update-channel"

const char *loginui_update_channel(const char *path);
void loginui_brand_channel_box(cairo_t *cr, double width, double height, double scale,
                               const char *label, double *x, double *y, double *w, double *h);
void loginui_render_brand_channel(cairo_t *cr, int width, int height, double scale,
                                  const char *label, double alpha);
double loginui_scene_seconds(void);
void loginui_rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r);
/* The families of the interface font, in order of preference. */
const char *loginui_font_family(void);
void loginui_text(cairo_t *cr, const char *font, const char *text,
                  double x, double y, int align, double r, double g, double b);
void loginui_text_size(cairo_t *cr, const char *font, const char *text, int *w, int *h);
void loginui_paint_background(cairo_t *cr, cairo_surface_t *bg, int width, int height);

#endif
