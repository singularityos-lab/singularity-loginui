#include "loginui.h"
#include "internal.h"

#include <glib/gstdio.h>
#include <math.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#define ROW_H 38.0
#define HEAD_H 28.0
#define COLUMN_W 260.0
#define PANEL_PAD 10.0
#define SWITCH_W 36.0
#define SWITCH_H 20.0
#define TEXT_SCALE 1.3

static const struct {
    const char *key;
    const char *label;
    const char *section;
} options[LOGINUI_ACCESS_COUNT] = {
    [LOGINUI_ACCESS_READER] = { "screen-reader", N_("Screen Reader"), N_("Seeing") },
    [LOGINUI_ACCESS_CONTRAST] = { "high-contrast", N_("High Contrast"), NULL },
    [LOGINUI_ACCESS_TEXT] = { "large-text", N_("Large Text"), NULL },
    [LOGINUI_ACCESS_ZOOM] = { "zoom", N_("Zoom"), NULL },
    [LOGINUI_ACCESS_INVERT] = { "invert-colors", N_("Invert Colors"), NULL },
    [LOGINUI_ACCESS_MOTION] = { "reduce-motion", N_("Reduce Motion"), NULL },
    [LOGINUI_ACCESS_KEYBOARD] = { "screen-keyboard", N_("Screen Keyboard"), N_("Typing") },
    [LOGINUI_ACCESS_STICKY] = { "sticky-keys", N_("Sticky Keys"), NULL },
    [LOGINUI_ACCESS_SLOW] = { "slow-keys", N_("Slow Keys"), NULL },
    [LOGINUI_ACCESS_BOUNCE] = { "bounce-keys", N_("Bounce Keys"), NULL },
    [LOGINUI_ACCESS_MOUSE] = { "mouse-keys", N_("Mouse Keys"), N_("Pointing") },
    [LOGINUI_ACCESS_DWELL] = { "hover-click", N_("Hover Click"), NULL },
};

static bool high_contrast;
static bool reduced_motion;

bool lui_high_contrast(void) {
    return high_contrast;
}

bool lui_access_reduced_motion(void) {
    return reduced_motion;
}

static void publish(const LoginUiAccess *a) {
    high_contrast = a->on[LOGINUI_ACCESS_CONTRAST];
    reduced_motion = a->on[LOGINUI_ACCESS_MOTION];
}

const char *loginui_access_label(LoginUiAccessOption option) {
    return options[option].label;
}

double loginui_access_scale(const LoginUiAccess *a) {
    return a->on[LOGINUI_ACCESS_TEXT] ? TEXT_SCALE : 1.0;
}

static const char *rc_path(void) {
    const char *path = getenv("LABWC_ACCESS_RC");
    return path && path[0] == '/' ? path : NULL;
}

/* The options are kept beside the file that the compositor reads. */
static char *store_path(void) {
    const char *rc = rc_path();
    if (!rc) return g_build_filename(g_get_user_state_dir(), "singularity-greeter", "access", NULL);
    char *dir = g_path_get_dirname(rc);
    char *path = g_build_filename(dir, "access", NULL);
    g_free(dir);
    return path;
}

void loginui_access_load(LoginUiAccess *a) {
    memset(a, 0, sizeof *a);
    a->focus = -1;
    char *path = store_path();
    GKeyFile *file = g_key_file_new();
    if (g_key_file_load_from_file(file, path, G_KEY_FILE_NONE, NULL))
        for (int i = 0; i < LOGINUI_ACCESS_COUNT; i++)
            a->on[i] = g_key_file_get_boolean(file, "Accessibility", options[i].key, NULL);
    g_key_file_free(file);
    g_free(path);
    publish(a);
}

static const char *yes_no(bool value) {
    return value ? "yes" : "no";
}

char *loginui_access_rc(const LoginUiAccess *a) {
    const bool *on = a->on;
    return g_strdup_printf(
        "<?xml version=\"1.0\"?>\n<labwc_config>\n  <accessibility>\n"
        "    <keyboardShortcuts>yes</keyboardShortcuts>\n"
        "    <stickyKeys><enabled>%s</enabled><twoKeyOff>yes</twoKeyOff></stickyKeys>\n"
        "    <slowKeys><enabled>%s</enabled><delay>300</delay></slowKeys>\n"
        "    <bounceKeys><enabled>%s</enabled><delay>300</delay></bounceKeys>\n"
        "    <mouseKeys><enabled>%s</enabled></mouseKeys>\n"
        "    <dwellClick><enabled>%s</enabled><time>1200</time><threshold>10</threshold></dwellClick>\n"
        "    <colorFilter>%s</colorFilter>\n"
        "  </accessibility>\n  <magnifier>\n    <enabled>%s</enabled>\n"
        "    <width>-1</width>\n    <height>-1</height>\n    <initScale>2.00</initScale>\n"
        "  </magnifier>\n</labwc_config>\n",
        yes_no(on[LOGINUI_ACCESS_STICKY]), yes_no(on[LOGINUI_ACCESS_SLOW]), yes_no(on[LOGINUI_ACCESS_BOUNCE]),
        yes_no(on[LOGINUI_ACCESS_MOUSE]), yes_no(on[LOGINUI_ACCESS_DWELL]),
        on[LOGINUI_ACCESS_INVERT] ? "inverted" : "none", yes_no(on[LOGINUI_ACCESS_ZOOM]));
}

void loginui_access_save(const LoginUiAccess *a) {
    publish(a);
    char *path = store_path();
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0755);
    GKeyFile *file = g_key_file_new();
    for (int i = 0; i < LOGINUI_ACCESS_COUNT; i++)
        g_key_file_set_boolean(file, "Accessibility", options[i].key, a->on[i]);
    GError *error = NULL;
    if (!g_key_file_save_to_file(file, path, &error)) {
        g_printerr("login screen: cannot save the accessibility options: %s\n", error->message);
        g_clear_error(&error);
    }
    if (rc_path()) {
        char *rc = loginui_access_rc(a);
        if (!g_file_set_contents(rc_path(), rc, -1, &error)) {
            g_printerr("login screen: cannot apply the accessibility options: %s\n", error->message);
            g_clear_error(&error);
        }
        g_free(rc);
    }
    g_key_file_free(file);
    g_free(dir);
    g_free(path);
}

/* The options of the user that is logged in. */
typedef enum { VALUE_SWITCH, VALUE_LARGE, VALUE_INVERTED } ValueKind;

static const struct {
    const char *schema;
    const char *key;
    ValueKind kind;
} desktop[LOGINUI_ACCESS_COUNT] = {
    [LOGINUI_ACCESS_READER] = { "org.gnome.desktop.a11y.applications", "screen-reader-enabled", VALUE_SWITCH },
    [LOGINUI_ACCESS_CONTRAST] = { "org.gnome.desktop.a11y.interface", "high-contrast", VALUE_SWITCH },
    [LOGINUI_ACCESS_TEXT] = { "org.gnome.desktop.interface", "text-scaling-factor", VALUE_LARGE },
    [LOGINUI_ACCESS_ZOOM] = { "org.gnome.desktop.a11y.applications", "screen-magnifier-enabled", VALUE_SWITCH },
    [LOGINUI_ACCESS_INVERT] = { "dev.sinty.desktop", "color-filter", VALUE_INVERTED },
    [LOGINUI_ACCESS_MOTION] = { "dev.sinty.desktop", "reduce-motion", VALUE_SWITCH },
    [LOGINUI_ACCESS_KEYBOARD] = { "dev.sinty.desktop", "screen-keyboard-enabled", VALUE_SWITCH },
    [LOGINUI_ACCESS_STICKY] = { "org.gnome.desktop.a11y.keyboard", "stickykeys-enable", VALUE_SWITCH },
    [LOGINUI_ACCESS_SLOW] = { "org.gnome.desktop.a11y.keyboard", "slowkeys-enable", VALUE_SWITCH },
    [LOGINUI_ACCESS_BOUNCE] = { "org.gnome.desktop.a11y.keyboard", "bouncekeys-enable", VALUE_SWITCH },
    [LOGINUI_ACCESS_MOUSE] = { "org.gnome.desktop.a11y.keyboard", "mousekeys-enable", VALUE_SWITCH },
    [LOGINUI_ACCESS_DWELL] = { "org.gnome.desktop.a11y.mouse", "dwell-click-enabled", VALUE_SWITCH },
};

static GSettings *desktop_option(int option) {
    GSettingsSchemaSource *source = g_settings_schema_source_get_default();
    GSettingsSchema *schema = source ? g_settings_schema_source_lookup(source, desktop[option].schema, TRUE) : NULL;
    if (!schema) return NULL;
    GSettings *settings = g_settings_schema_has_key(schema, desktop[option].key)
        ? g_settings_new_full(schema, NULL, NULL) : NULL;
    g_settings_schema_unref(schema);
    return settings;
}

void loginui_access_load_desktop(LoginUiAccess *a) {
    memset(a, 0, sizeof *a);
    a->focus = -1;
    for (int i = 0; i < LOGINUI_ACCESS_COUNT; i++) {
        GSettings *settings = desktop_option(i);
        if (!settings) continue;
        const char *key = desktop[i].key;
        if (desktop[i].kind == VALUE_LARGE) {
            a->on[i] = g_settings_get_double(settings, key) > 1.1;
        } else if (desktop[i].kind == VALUE_INVERTED) {
            char *filter = g_settings_get_string(settings, key);
            a->on[i] = !strcmp(filter, "inverted");
            g_free(filter);
        } else {
            a->on[i] = g_settings_get_boolean(settings, key);
        }
        g_object_unref(settings);
    }
    publish(a);
}

void loginui_access_save_desktop(const LoginUiAccess *a, LoginUiAccessOption option) {
    publish(a);
    GSettings *settings = desktop_option(option);
    if (!settings) return;
    const char *key = desktop[option].key;
    bool on = a->on[option];
    if (desktop[option].kind == VALUE_LARGE) g_settings_set_double(settings, key, on ? 1.25 : 1.0);
    else if (desktop[option].kind == VALUE_INVERTED) g_settings_set_string(settings, key, on ? "inverted" : "none");
    else g_settings_set_boolean(settings, key, on);
    g_settings_sync();
    g_object_unref(settings);
}

/* Speech */

static GPid speaking;

static void spoken(GPid pid, gint status, gpointer data) {
    (void)status; (void)data;
    if (pid == speaking) speaking = 0;
    g_spawn_close_pid(pid);
}

static void speak_with_program(const char *text) {
    char *program = g_find_program_in_path("espeak-ng");
    if (!program) return;
    if (speaking) kill(speaking, SIGTERM);
    char *argv[] = { program, "--", (char *)text, NULL };
    GPid pid = 0;
    if (g_spawn_async(NULL, argv, NULL, G_SPAWN_DO_NOT_REAP_CHILD | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                      NULL, NULL, &pid, NULL)) {
        speaking = pid;
        g_child_watch_add(pid, spoken, NULL);
    }
    g_free(program);
}

static void announced(GObject *source, GAsyncResult *result, gpointer data) {
    char *text = data;
    GVariant *reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, NULL);
    if (reply) g_variant_unref(reply);
    else speak_with_program(text);
    g_free(text);
}

void loginui_access_say(const LoginUiAccess *a, const char *text) {
    if (!a->on[LOGINUI_ACCESS_READER] || !text || !text[0]) return;
    static GDBusConnection *bus;
    static bool looked;
    if (!looked) {
        looked = true;
        bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
        if (bus) g_dbus_connection_set_exit_on_close(bus, FALSE);
    }
    if (!bus) {
        speak_with_program(text);
        return;
    }
    g_dbus_connection_call(bus, "dev.sinty.Speech1", "/dev/sinty/Speech1", "dev.sinty.Speech1", "Announce",
                           g_variant_new("(s)", text), G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, 5000, NULL,
                           announced, g_strdup(text));
}

void loginui_access_say_option(const LoginUiAccess *a, int option) {
    if (option < 0 || option >= LOGINUI_ACCESS_COUNT) return;
    char *text = g_strdup_printf(a->on[option] ? _("%s, on") : _("%s, off"), _(options[option].label));
    loginui_access_say(a, text);
    g_free(text);
}

bool loginui_access_toggle(LoginUiAccess *a, int option) {
    if (option < 0 || option >= LOGINUI_ACCESS_COUNT) return false;
    if (option == LOGINUI_ACCESS_READER && a->on[option]) loginui_access_say(a, _("Screen Reader, off"));
    a->on[option] = !a->on[option];
    publish(a);
    loginui_access_say_option(a, option);
    return true;
}

/* Drawing */

void loginui_access_glyph(cairo_t *cr, double cx, double cy, double r, LoginUiColor color) {
    double u = r / 18.0;
    loginui_set_color(cr, color);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy - 7.2 * u, 2.1 * u, 0, 2 * M_PI);
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.9 * u);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, cx - 6.6 * u, cy - 3.2 * u);
    cairo_line_to(cr, cx - 1.6 * u, cy - 2.0 * u);
    cairo_line_to(cr, cx + 1.6 * u, cy - 2.0 * u);
    cairo_line_to(cr, cx + 6.6 * u, cy - 3.2 * u);
    cairo_move_to(cr, cx - 1.6 * u, cy - 2.0 * u);
    cairo_line_to(cr, cx - 1.6 * u, cy + 2.0 * u);
    cairo_line_to(cr, cx - 3.6 * u, cy + 8.4 * u);
    cairo_move_to(cr, cx + 1.6 * u, cy - 2.0 * u);
    cairo_line_to(cr, cx + 1.6 * u, cy + 2.0 * u);
    cairo_line_to(cr, cx + 3.6 * u, cy + 8.4 * u);
    cairo_move_to(cr, cx - 1.6 * u, cy + 2.0 * u);
    cairo_line_to(cr, cx + 1.6 * u, cy + 2.0 * u);
    cairo_stroke(cr);
}

void loginui_access_focus_ring(cairo_t *cr, double x, double y, double w, double h, double radius) {
    lui_rounded_rect(cr, x - 3, y - 3, w + 6, h + 6, radius + 3);
    loginui_set_color(cr, loginui_style()->focus);
    cairo_set_line_width(cr, 2.5);
    cairo_stroke(cr);
}

static void draw_switch(cairo_t *cr, double x, double y, bool on) {
    const LoginUiStyle *s = loginui_style();
    double r = SWITCH_H / 2.0;
    lui_rounded_rect(cr, x, y, SWITCH_W, SWITCH_H, r);
    loginui_set_color(cr, on ? s->accent : s->field);
    cairo_fill(cr);
    lui_rounded_rect(cr, x + 0.5, y + 0.5, SWITCH_W - 1, SWITCH_H - 1, r);
    loginui_set_color(cr, on ? s->accent : s->dim);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);

    double knob = on ? x + SWITCH_W - r : x + r;
    LoginUiColor ink = on ? s->accent_fg : s->text;
    loginui_set_color(cr, ink);
    cairo_arc(cr, knob, y + r, r - 3.5, 0, 2 * M_PI);
    cairo_fill(cr);
    cairo_set_line_width(cr, 1.6);
    if (on) {
        cairo_move_to(cr, x + r, y + r - 3.5);
        cairo_line_to(cr, x + r, y + r + 3.5);
    } else {
        cairo_new_sub_path(cr);
        cairo_arc(cr, x + SWITCH_W - r, y + r, 3.0, 0, 2 * M_PI);
    }
    loginui_set_color(cr, on ? s->accent_fg : s->dim);
    cairo_stroke(cr);
}

static double options_height(int from, int to) {
    double h = 0;
    for (int i = from; i < to; i++) h += ROW_H + (options[i].section ? HEAD_H : 0);
    return h;
}

static void render_column(cairo_t *cr, LoginUiAccess *a, int from, int to, double x, double y, double w) {
    const LoginUiStyle *s = loginui_style();
    for (int i = from; i < to; i++) {
        if (options[i].section) {
            lui_draw_fit(cr, "Sans Semi-Bold 10", _(options[i].section), x + 12, y + HEAD_H / 2.0 + 3, w - 24, s->dim);
            y += HEAD_H;
        }
        a->row[i] = (LoginUiRect){ x, y, w, ROW_H };
        if (i == a->focus) {
            lui_rounded_rect(cr, x, y + 1, w, ROW_H - 2, 9);
            loginui_set_color(cr, s->card);
            cairo_fill(cr);
            loginui_access_focus_ring(cr, x + 3, y + 4, w - 6, ROW_H - 8, 6);
        }
        lui_draw_fit(cr, "Sans 12", _(options[i].label), x + 12, y + ROW_H / 2.0, w - 36 - SWITCH_W, s->text);
        draw_switch(cr, x + w - 12 - SWITCH_W, y + (ROW_H - SWITCH_H) / 2.0, a->on[i]);
        y += ROW_H;
    }
}

void loginui_access_render(cairo_t *cr, LoginUiAccess *a, double right, double top, double width, double height) {
    memset(a->row, 0, sizeof a->row);
    if (!a->open) return;
    double tall = options_height(0, LOGINUI_ACCESS_COUNT) + 2 * PANEL_PAD;
    int split = LOGINUI_ACCESS_COUNT;
    if (tall > height - top - 12 && width >= 2 * COLUMN_W + 40) split = LOGINUI_ACCESS_KEYBOARD;
    int columns = split < LOGINUI_ACCESS_COUNT ? 2 : 1;
    double column = fmin(COLUMN_W, (width - 24 - 2 * PANEL_PAD) / columns);
    double w = columns * column + 2 * PANEL_PAD;
    double h = columns == 1 ? tall
        : fmax(options_height(0, split), options_height(split, LOGINUI_ACCESS_COUNT)) + 2 * PANEL_PAD;
    double scale = fmin(1.0, (height - top - 12) / h);
    double x = fmax(12, right - w * scale);

    cairo_save(cr);
    cairo_translate(cr, x, top);
    cairo_scale(cr, scale, scale);
    loginui_surface(cr, 0, 0, w, h, 16);
    render_column(cr, a, 0, split, PANEL_PAD, PANEL_PAD, column);
    render_column(cr, a, split, LOGINUI_ACCESS_COUNT, PANEL_PAD + column, PANEL_PAD, column);
    cairo_restore(cr);
    for (int i = 0; i < LOGINUI_ACCESS_COUNT; i++) {
        LoginUiRect *r = &a->row[i];
        *r = (LoginUiRect){ x + r->x * scale, top + r->y * scale, r->w * scale, r->h * scale };
    }
    a->panel = (LoginUiRect){ x, top, w * scale, h * scale };
}

static bool inside(LoginUiRect r, double x, double y) {
    return r.w > 0 && x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

int loginui_access_option_at(const LoginUiAccess *a, double x, double y) {
    if (!a->open) return -1;
    for (int i = 0; i < LOGINUI_ACCESS_COUNT; i++)
        if (inside(a->row[i], x, y)) return i;
    return -1;
}

bool loginui_access_contains(const LoginUiAccess *a, double x, double y) {
    return a->open && inside(a->panel, x, y);
}

void loginui_access_open(LoginUiAccess *a, bool open, bool from_keyboard) {
    a->open = open;
    a->focus = open && from_keyboard ? 0 : -1;
    if (!open) return;
    loginui_access_say(a, _("Accessibility options. Use the arrow keys to move and Space to switch."));
}

int loginui_access_shortcut(uint32_t sym, bool logo, bool alt) {
    if (!logo || !alt) return -1;
    if (sym == XKB_KEY_s || sym == XKB_KEY_S) return LOGINUI_ACCESS_READER;
    if (sym == XKB_KEY_8) return LOGINUI_ACCESS_ZOOM;
    return -1;
}

LoginUiAccessKey loginui_access_key(LoginUiAccess *a, uint32_t sym, bool shift, int *option) {
    *option = -1;
    if (!a->open) return LOGINUI_ACCESS_KEY_IGNORED;
    int step = 0;
    switch (sym) {
    case XKB_KEY_Escape:
        loginui_access_open(a, false, true);
        return LOGINUI_ACCESS_KEY_CLOSED;
    case XKB_KEY_Down: step = 1; break;
    case XKB_KEY_Up: step = -1; break;
    case XKB_KEY_ISO_Left_Tab: step = -1; break;
    case XKB_KEY_Tab: step = shift ? -1 : 1; break;
    case XKB_KEY_Home: a->focus = 0; break;
    case XKB_KEY_End: a->focus = LOGINUI_ACCESS_COUNT - 1; break;
    case XKB_KEY_space:
    case XKB_KEY_KP_Space:
    case XKB_KEY_Return:
    case XKB_KEY_KP_Enter:
        if (a->focus < 0) return LOGINUI_ACCESS_KEY_USED;
        *option = a->focus;
        return LOGINUI_ACCESS_KEY_TOGGLE;
    default:
        return LOGINUI_ACCESS_KEY_USED;
    }
    if (step) {
        int from = a->focus < 0 ? (step > 0 ? -1 : 0) : a->focus;
        a->focus = (from + step + LOGINUI_ACCESS_COUNT) % LOGINUI_ACCESS_COUNT;
    }
    loginui_access_say_option(a, a->focus);
    return LOGINUI_ACCESS_KEY_USED;
}
