#include "loginui.h"
#include "internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <gio/gio.h>
#include <pango/pangocairo.h>

cairo_surface_t *loginui_load_brand_logo(void) {
    const char *path = getenv("SINGULARITY_SPLASH_LOGO");
    if (!path || !path[0]) path = LOGINUI_BRAND_LOGO_PATH;
    return loginui_load_image(path, LOGINUI_BRAND_LOGO_SIZE * 2, LOGINUI_BRAND_LOGO_SIZE * 2);
}

void loginui_render_brand(cairo_t *cr, int width, int height,
                          cairo_surface_t *logo, double track_alpha,
                          double phase) {
    double w = width, h = height;
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    cairo_set_source_rgb(cr, LOGINUI_BRAND_RED, LOGINUI_BRAND_GREEN, LOGINUI_BRAND_BLUE);
    cairo_paint(cr);

    LoginUiBrandLayout l;
    loginui_brand_layout(w, h, 1.0, &l);
    if (logo) {
        int lw = cairo_image_surface_get_width(logo);
        int lh = cairo_image_surface_get_height(logo);
        if (lw > 0 && lh > 0) {
            cairo_save(cr);
            cairo_translate(cr, l.logo_x, l.logo_y);
            cairo_scale(cr, l.logo_size / lw, l.logo_size / lh);
            cairo_set_source_surface(cr, logo, 0, 0);
            cairo_paint(cr);
            cairo_restore(cr);
        }
    }

    if (track_alpha > 0.0) {
        double r = l.bar_h / 2.0;
        lui_rounded_rect(cr, l.bar_x, l.bar_y, l.bar_w, l.bar_h, r);
        cairo_set_source_rgba(cr, 1, 1, 1, 0.12 * track_alpha);
        cairo_fill(cr);
        double seg_w = l.bar_w * 0.30;
        double t = 0.5 + 0.5 * sin(phase * 1.6);
        lui_rounded_rect(cr, l.bar_x + t * (l.bar_w - seg_w), l.bar_y, seg_w, l.bar_h, r);
        cairo_set_source_rgba(cr, 1, 1, 1, 0.85 * track_alpha);
        cairo_fill(cr);
    }
    cairo_restore(cr);
}

GSettingsSchema *lui_desktop_schema(void) {
    const char *schema_id = getenv("SINGULARITY_DESKTOP_SCHEMA");
    if (!schema_id || !schema_id[0]) schema_id = "dev.sinty.desktop";
    GSettingsSchemaSource *source = g_settings_schema_source_get_default();
    return source ? g_settings_schema_source_lookup(source, schema_id, TRUE) : NULL;
}

bool loginui_reduced_motion(void) {
    const char *forced = getenv("SINGULARITY_REDUCE_MOTION");
    if (forced && forced[0]) return forced[0] == '1';
    if (lui_access_reduced_motion()) return true;
    GSettingsSchema *schema = lui_desktop_schema();
    if (!schema) return false;
    bool reduced = false;
    if (g_settings_schema_has_key(schema, "reduce-motion")) {
        GSettings *settings = g_settings_new_full(schema, NULL, NULL);
        reduced = g_settings_get_boolean(settings, "reduce-motion");
        g_object_unref(settings);
    }
    g_settings_schema_unref(schema);
    return reduced;
}

double loginui_scene_seconds(void) {
    return (loginui_reduced_motion() ? LOGINUI_MOTION_SMALL_MS : LOGINUI_MOTION_SCENE_MS) / 1000.0;
}

void loginui_brand_layout(double width, double height, double scale,
                          LoginUiBrandLayout *out) {
    if (scale <= 0.0) scale = 1.0;
    double pw = width * scale, ph = height * scale;
    double size = fmax(64.0, floor(ph * 0.12));
    if (size > pw * 0.25) size = floor(pw * 0.25);
    double top = floor((ph - size) / 2.0);
    double left = floor((pw - size) / 2.0);
    double bar_w = floor(size * 1.4);
    double bar_h = fmax(2.0, floor(size / 48.0));
    out->logo_size = size / scale;
    out->logo_x = left / scale;
    out->logo_y = top / scale;
    out->bar_w = bar_w / scale;
    out->bar_h = bar_h / scale;
    out->bar_x = floor((pw - bar_w) / 2.0) / scale;
    out->bar_y = (top + size + floor(size * 0.45)) / scale;
}

void loginui_render_brand_progress(cairo_t *cr, int width, int height,
                                   double scale, cairo_surface_t *logo,
                                   double progress, double bar_alpha) {
    LoginUiBrandLayout l;
    loginui_brand_layout(width, height, scale, &l);
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    cairo_set_source_rgb(cr, LOGINUI_BRAND_RED, LOGINUI_BRAND_GREEN, LOGINUI_BRAND_BLUE);
    cairo_paint(cr);
    if (logo) {
        int lw = cairo_image_surface_get_width(logo);
        int lh = cairo_image_surface_get_height(logo);
        if (lw > 0 && lh > 0) {
            cairo_save(cr);
            cairo_translate(cr, l.logo_x, l.logo_y);
            cairo_scale(cr, l.logo_size / lw, l.logo_size / lh);
            cairo_set_source_surface(cr, logo, 0, 0);
            cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
            cairo_paint(cr);
            cairo_restore(cr);
        }
    }
    if (bar_alpha > 0.0) {
        double r = l.bar_h / 2.0;
        lui_rounded_rect(cr, l.bar_x, l.bar_y, l.bar_w, l.bar_h, r);
        cairo_set_source_rgba(cr, 1, 1, 1, 0.18 * bar_alpha);
        cairo_fill(cr);
        if (progress < 0.0) progress = 0.0;
        if (progress > 1.0) progress = 1.0;
        double fill = l.bar_w * progress;
        if (fill >= l.bar_h) {
            lui_rounded_rect(cr, l.bar_x, l.bar_y, fill, l.bar_h, r);
            cairo_set_source_rgba(cr, 1, 1, 1, 0.92 * bar_alpha);
            cairo_fill(cr);
        }
    }
    cairo_restore(cr);
}

double loginui_progress_curve(double from, double to, double elapsed,
                              double tau) {
    if (elapsed <= 0.0 || tau <= 0.0) return from;
    return from + (to - from) * (1.0 - exp(-elapsed / tau));
}

bool loginui_progress_read(const char *path, double *value) {
    FILE *f = fopen(path, "r");
    if (!f) return false;
    double v = 0.0;
    int n = fscanf(f, "%lf", &v);
    fclose(f);
    if (n != 1 || v < 0.0 || v > 1.0) return false;
    *value = v;
    return true;
}

void loginui_progress_write(const char *path, double value) {
    char tmp[512];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "%.4f\n", value);
    fclose(f);
    chmod(tmp, 0644);
    rename(tmp, path);
}

static void notice_font(double logo_size, char *out, size_t len) {
    int pt = (int)floor(logo_size / 10.0);
    if (pt < 11) pt = 11;
    snprintf(out, len, "Sans %d", pt);
}

void loginui_brand_notice_box(cairo_t *cr, double width, double height, double scale,
                              const char *text, double *x, double *y, double *w, double *h) {
    LoginUiBrandLayout l;
    loginui_brand_layout(width, height, scale, &l);
    char font[32];
    notice_font(l.logo_size, font, sizeof font);
    double box_w = fmin(width * 0.9, floor(l.logo_size * 4.2));
    *w = box_w;
    *x = floor((width - box_w) / 2.0);
    *y = l.bar_y + l.bar_h + floor(l.logo_size * 0.35);
    *h = text && text[0] ? lui_wrapped_height(cr, font, text, box_w) : 0;
}

void loginui_render_brand_notice(cairo_t *cr, int width, int height, double scale,
                                 const char *text, double alpha) {
    if (!text || !text[0] || alpha <= 0.0) return;
    LoginUiBrandLayout l;
    loginui_brand_layout(width, height, scale, &l);
    char font[32];
    notice_font(l.logo_size, font, sizeof font);
    double x, y, w, h;
    loginui_brand_notice_box(cr, width, height, scale, text, &x, &y, &w, &h);
    cairo_save(cr);
    cairo_push_group(cr);
    cairo_font_options_t *fo = cairo_font_options_create();
    cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_GRAY);
    cairo_set_font_options(cr, fo);
    cairo_font_options_destroy(fo);
    lui_draw_wrapped(cr, font, text, x, y, w, (LoginUiColor){ 0.86, 0.86, 0.88, 1 });
    cairo_pop_group_to_source(cr);
    cairo_paint_with_alpha(cr, alpha);
    cairo_restore(cr);
}

static PangoLayout *channel_layout(cairo_t *cr, double logo_size, const char *label) {
    int pt = (int)floor(logo_size / 16.0);
    if (pt < 8) pt = 8;
    PangoLayout *layout = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_new();
    pango_font_description_set_family(fd, "Inter,Inter Variable,Sans");
    pango_font_description_set_weight(fd, PANGO_WEIGHT_SEMIBOLD);
    pango_font_description_set_size(fd, pt * PANGO_SCALE);
    pango_layout_set_font_description(layout, fd);
    pango_font_description_free(fd);
    PangoAttrList *attrs = pango_attr_list_new();
    pango_attr_list_insert(attrs, pango_attr_letter_spacing_new(pt * PANGO_SCALE / 4));
    pango_layout_set_attributes(layout, attrs);
    pango_attr_list_unref(attrs);
    pango_layout_set_text(layout, label, -1);
    return layout;
}

void loginui_brand_channel_box(cairo_t *cr, double width, double height, double scale,
                               const char *label, double *x, double *y, double *w, double *h) {
    LoginUiBrandLayout l;
    loginui_brand_layout(width, height, scale, &l);
    *y = l.bar_y + l.bar_h + floor(l.logo_size * 0.12);
    *x = floor(width / 2.0);
    *w = *h = 0;
    if (!label || !label[0]) return;
    PangoLayout *layout = channel_layout(cr, l.logo_size, label);
    int tw, th;
    pango_layout_get_pixel_size(layout, &tw, &th);
    g_object_unref(layout);
    *w = tw;
    *h = th;
    *x = floor((width - tw) / 2.0);
}

void loginui_render_brand_channel(cairo_t *cr, int width, int height, double scale,
                                  const char *label, double alpha) {
    if (!label || !label[0] || alpha <= 0.0) return;
    LoginUiBrandLayout l;
    loginui_brand_layout(width, height, scale, &l);
    double x, y, w, h;
    loginui_brand_channel_box(cr, width, height, scale, label, &x, &y, &w, &h);
    PangoLayout *layout = channel_layout(cr, l.logo_size, label);
    cairo_save(cr);
    cairo_font_options_t *fo = cairo_font_options_create();
    cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_GRAY);
    pango_cairo_context_set_font_options(pango_layout_get_context(layout), fo);
    pango_layout_context_changed(layout);
    cairo_font_options_destroy(fo);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.55 * alpha);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, layout);
    cairo_restore(cr);
    g_object_unref(layout);
}
