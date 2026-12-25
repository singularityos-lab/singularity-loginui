#include "loginui.h"

#include <assert.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <string.h>
#include <xkbcommon/xkbcommon-keysyms.h>

static void test_kept_and_applied(const char *dir) {
    char *rc = g_build_filename(dir, "access.xml", NULL);
    g_setenv("LABWC_ACCESS_RC", rc, TRUE);
    LoginUiAccess a;
    loginui_access_load(&a);
    for (int i = 0; i < LOGINUI_ACCESS_COUNT; i++) assert(!a.on[i]);

    loginui_access_toggle(&a, LOGINUI_ACCESS_ZOOM);
    loginui_access_toggle(&a, LOGINUI_ACCESS_STICKY);
    loginui_access_save(&a);

    char *text = NULL;
    assert(g_file_get_contents(rc, &text, NULL, NULL));
    assert(strstr(text, "<stickyKeys><enabled>yes"));
    assert(strstr(text, "<slowKeys><enabled>no"));
    assert(strstr(text, "<magnifier>\n    <enabled>yes"));
    assert(strstr(text, "<colorFilter>none"));
    g_free(text);

    LoginUiAccess b;
    loginui_access_load(&b);
    assert(b.on[LOGINUI_ACCESS_ZOOM] && b.on[LOGINUI_ACCESS_STICKY] && !b.on[LOGINUI_ACCESS_SLOW]);
    g_free(rc);
}

static void test_keyboard(void) {
    LoginUiAccess a = { .focus = -1 };
    int option;
    assert(loginui_access_key(&a, XKB_KEY_Down, false, &option) == LOGINUI_ACCESS_KEY_IGNORED);
    loginui_access_open(&a, true, true);
    assert(a.focus == 0);
    loginui_access_key(&a, XKB_KEY_Up, false, &option);
    assert(a.focus == LOGINUI_ACCESS_COUNT - 1);
    loginui_access_key(&a, XKB_KEY_Tab, false, &option);
    loginui_access_key(&a, XKB_KEY_Down, false, &option);
    assert(a.focus == 1);
    assert(loginui_access_key(&a, XKB_KEY_space, false, &option) == LOGINUI_ACCESS_KEY_TOGGLE);
    assert(option == LOGINUI_ACCESS_CONTRAST);
    assert(loginui_access_key(&a, XKB_KEY_x, false, &option) == LOGINUI_ACCESS_KEY_USED);
    assert(loginui_access_key(&a, XKB_KEY_Escape, false, &option) == LOGINUI_ACCESS_KEY_CLOSED);
    assert(!a.open);
    assert(loginui_access_shortcut(XKB_KEY_s, true, true) == LOGINUI_ACCESS_READER);
    assert(loginui_access_shortcut(XKB_KEY_s, false, true) == -1);
}

static void test_layout(int width, int height) {
    LoginUiAccess a = { .open = true, .focus = 2 };
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t *cr = cairo_create(surface);
    loginui_access_render(cr, &a, width - 16, 62, width, height);
    for (int i = 0; i < LOGINUI_ACCESS_COUNT; i++) {
        LoginUiRect r = a.row[i];
        assert(r.w > 100 && r.h > 12);
        assert(r.x >= 0 && r.x + r.w <= width && r.y >= 62 && r.y + r.h <= height);
        assert(loginui_access_option_at(&a, r.x + r.w / 2, r.y + r.h / 2) == i);
        assert(loginui_access_contains(&a, r.x + 1, r.y + 1));
    }
    assert(loginui_access_option_at(&a, 1, 1) == -1);
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
}

int main(void) {
    char *dir = g_dir_make_tmp("access-XXXXXX", NULL);
    test_kept_and_applied(dir);
    test_keyboard();
    test_layout(1920, 1080);
    test_layout(1280, 800);
    test_layout(800, 480);
    test_layout(400, 860);
    const char *names[] = { "access", "access.xml" };
    for (size_t i = 0; i < G_N_ELEMENTS(names); i++) {
        char *path = g_build_filename(dir, names[i], NULL);
        g_remove(path);
        g_free(path);
    }
    g_rmdir(dir);
    g_free(dir);
    return 0;
}
