/* Silk: the orb web the spider weaves, and the text it writes in web threads.
 * The heavy drawing is done once into two small cached images; every frame only blits them
 * (clipped, to show how far the spider has got) and draws a few anchor threads. */
#define _GNU_SOURCE
#include "spidereko.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef HAVE_PANGO
#include <pango/pangocairo.h>
#endif

#define PAD 4.0                              /* room around the silk text for the outline */
#define ORB_RADIUS 12.0                      /* body units */

/* ================================================================== text */
static cairo_t *scratch(void)
{
    static cairo_t *cr;
    if (!cr) {
        cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
        cr = cairo_create(sf);
        cairo_surface_destroy(sf);           /* the context keeps it alive */
    }
    return cr;
}

#ifdef HAVE_PANGO
static PangoLayout *make_layout(cairo_t *cr, const char *s, double px, int bold)
{
    PangoLayout *lay = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_new();
    pango_font_description_set_family(fd, "Sans");
    pango_font_description_set_weight(fd, bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
    pango_font_description_set_absolute_size(fd, px * PANGO_SCALE);
    pango_layout_set_font_description(lay, fd);
    pango_font_description_free(fd);
    pango_layout_set_text(lay, s, -1);
    return lay;
}
#endif

double rich_text_width(cairo_t *cr, const char *s, double px, int bold)
{
#ifdef HAVE_PANGO
    PangoLayout *lay = make_layout(cr, s, px, bold);
    int w = 0, h = 0;
    pango_layout_get_pixel_size(lay, &w, &h);
    g_object_unref(lay);
    return w;
#else
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, px);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    return e.x_advance;
#endif
}

void rich_text(cairo_t *cr, double x, double baseline, const char *s, double px, int bold, Rgba c)
{
    cairo_set_source_rgba(cr, c.r, c.g, c.b, c.a);
#ifdef HAVE_PANGO
    PangoLayout *lay = make_layout(cr, s, px, bold);
    double bl = pango_layout_get_baseline(lay) / (double)PANGO_SCALE;
    cairo_move_to(cr, x, baseline - bl);
    pango_cairo_show_layout(cr, lay);
    g_object_unref(lay);
#else
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, px);
    cairo_move_to(cr, x, baseline);
    cairo_show_text(cr, s);
#endif
}

/* Measures the ink box of the text; with add_path also appends its outline to the path of cr,
 * placed so that the top-left corner of the ink box is at (0, 0). */
static void text_outline(cairo_t *cr, const char *s, double px, double *w, double *h, int add_path)
{
#ifdef HAVE_PANGO
    PangoLayout *lay = make_layout(cr, s, px, 1);
    PangoRectangle ink, logical;
    pango_layout_get_pixel_extents(lay, &ink, &logical);
    *w = ink.width;
    *h = ink.height;
    if (add_path) {
        cairo_move_to(cr, -ink.x, -ink.y);
        pango_cairo_layout_path(cr, lay);
    }
    g_object_unref(lay);
#else
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, px);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    *w = e.width;
    *h = e.height;
    if (add_path) {
        cairo_move_to(cr, -e.x_bearing, -e.y_bearing);
        cairo_text_path(cr, s);
    }
#endif
}

/* ================================================================== layout (what is to be drawn, and how big) */
static struct {
    int ready, istext;
    char text[WEBTEXT_MAX];
    double u, max_w, px, w, h, R;            /* image size of the silk text (w, h); radius of the orb web (R) */
    cairo_surface_t *layer[2];
    Rgba silk;
} W;

static void free_layers(void)
{
    for (int i = 0; i < 2; i++) {
        if (W.layer[i]) cairo_surface_destroy(W.layer[i]);
        W.layer[i] = NULL;
    }
}

void web_layout(const char *text, double u, double max_w)
{
    char t[WEBTEXT_MAX];
    while (*text == ' ') text++;                         /* leading / trailing blanks do not count */
    snprintf(t, sizeof t, "%s", text);
    size_t n = strlen(t);
    while (n && t[n - 1] == ' ') t[--n] = 0;
    if (W.ready && !strcmp(t, W.text) && W.u == u && fabs(W.max_w - max_w) < 1.0) return;

    free_layers();
    W.ready = 1;
    snprintf(W.text, sizeof W.text, "%s", t);
    W.u = u;
    W.max_w = max_w;
    W.R = ORB_RADIUS * u;
    W.istext = t[0] != 0;
    if (W.istext) {
        cairo_t *cr = scratch();
        double px = 7.5 * u, w, h;
        text_outline(cr, t, px, &w, &h, 0);
        double avail = fmax(max_w - 2 * PAD, 40.0);
        if (w > avail) {                                  /* a long text is made smaller to fit the screen */
            px *= avail / w;
            text_outline(cr, t, px, &w, &h, 0);
        }
        W.px = px;
        W.w = ceil(w) + 2 * PAD;
        W.h = ceil(h) + 2 * PAD;
    }
}

int web_is_text(void) { return W.ready && W.istext; }
double web_half_w(void) { return W.istext ? W.w / 2 : W.R; }
double web_half_h(void) { return W.istext ? W.h / 2 : W.R; }

static double orb_image(void) { return 2 * (W.R + 3.0 * W.u + PAD); }

void web_bounds(const Sim *s, double *x0, double *y0, double *x1, double *y1)
{
    cplx c = sim_web_center(s), h = s->web_hang;
    double u = s->u;
    if (W.istext) {
        double hw = W.w / 2, hh = W.h / 2;
        *x0 = creal(c) - hw - 4 * u;
        *x1 = creal(c) + hw + 4 * u;
        *y0 = fmin(cimag(c) - hh - 3.5 * u, cimag(h) - 7 * u) - 2;
        *y1 = cimag(c) + hh + 2;
    } else {
        double r = orb_image() / 2 + 2;
        *x0 = creal(c) - r;
        *x1 = creal(c) + r;
        *y0 = cimag(c) - r;
        *y1 = cimag(c) + r;
    }
}

/* ================================================================== drawing the silk */
static void silk_rgba(cairo_t *cr, Rgba c, double a) { cairo_set_source_rgba(cr, c.r, c.g, c.b, c.a * a); }

/* strokes the current path as one silk thread: a faint dark edge (so it shows on light desktops), then the thread */
static void stroke_silk(cairo_t *cr, Rgba silk, double width, double alpha)
{
    cairo_set_source_rgba(cr, 0, 0, 0, 0.26 * alpha);
    cairo_set_line_width(cr, width + 1.6);
    cairo_stroke_preserve(cr);
    silk_rgba(cr, silk, alpha);
    cairo_set_line_width(cr, width);
    cairo_stroke(cr);
}

static double rnd(unsigned *st)
{
    *st = *st * 1664525u + 1013904223u;
    return ((*st >> 8) & 0xffff) / 65535.0;
}

static cplx polar(double r, double a) { return r * (cos(a) + I * sin(a)); }
static void pt_move(cairo_t *cr, cplx z) { cairo_move_to(cr, creal(z), cimag(z)); }
static void pt_line(cairo_t *cr, cplx z) { cairo_line_to(cr, creal(z), cimag(z)); }

static void build_text(void)
{
    int iw = (int)W.w, ih = (int)W.h;
    cairo_surface_t *img = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, iw, ih);
    cairo_t *cr = cairo_create(img);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_translate(cr, PAD, PAD);
    double tw, th;
    cairo_new_path(cr);
    text_outline(cr, W.text, W.px, &tw, &th, 1);
    cairo_path_t *glyphs = cairo_copy_path(cr);
    double sp = fmax(2.2, 0.5 * W.u);

    cairo_new_path(cr);                                  /* 1. a dark edge around the letters */
    cairo_append_path(cr, glyphs);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.34);
    cairo_set_line_width(cr, 2.8);
    cairo_stroke(cr);

    cairo_new_path(cr);                                  /* 2. a faint body of silk */
    cairo_append_path(cr, glyphs);
    silk_rgba(cr, W.silk, 0.22);
    cairo_fill(cr);

    cairo_save(cr);                                      /* 3. threads criss-crossing inside the letters */
    cairo_new_path(cr);
    cairo_append_path(cr, glyphs);
    cairo_clip(cr);
    cairo_new_path(cr);
    for (double k = -th; k <= tw; k += sp) { cairo_move_to(cr, k, 0); cairo_line_to(cr, k + th, th); }
    for (double k = 0; k <= tw + th; k += sp) { cairo_move_to(cr, k, 0); cairo_line_to(cr, k - th, th); }
    silk_rgba(cr, W.silk, 0.9);
    cairo_set_line_width(cr, 0.9);
    cairo_stroke(cr);
    cairo_restore(cr);

    cairo_new_path(cr);                                  /* 4. the outline thread */
    cairo_append_path(cr, glyphs);
    silk_rgba(cr, W.silk, 1.0);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);

    cairo_path_destroy(glyphs);
    cairo_destroy(cr);
    cairo_surface_flush(img);
    W.layer[0] = img;
}

static void build_orb(void)
{
    enum { NR = 13 };
    double u = W.u, R = W.R, size = orb_image(), c0 = size / 2;
    cplx C = c0 + I * c0, tip[NR];
    double ang[NR], len[NR];
    unsigned st = 20240611u;
    for (int i = 0; i < NR; i++) {
        ang[i] = 2 * M_PI * (i + (rnd(&st) - 0.5) * 0.35) / NR + 0.3;
        len[i] = R * (0.86 + 0.14 * rnd(&st));
        tip[i] = C + polar(len[i], ang[i]);
    }
    int isz = (int)ceil(size);

    /* layer 0: the frame - radial threads, the outer polygon and the anchor threads that hold it */
    cairo_surface_t *img = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, isz, isz);
    cairo_t *cr = cairo_create(img);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_new_path(cr);
    for (int i = 0; i < NR; i++) {
        pt_move(cr, C);
        pt_line(cr, tip[i]);
        pt_move(cr, tip[i]);
        pt_line(cr, tip[(i + 1) % NR]);
        if (i % 3 == 0) {
            cplx end = tip[i] + polar((2.1 + 0.6 * rnd(&st)) * u, ang[i]);
            pt_move(cr, tip[i]);
            pt_line(cr, end);
            cairo_new_sub_path(cr);
            cairo_arc(cr, creal(end), cimag(end), fmax(1.2, 0.3 * u), 0, 2 * M_PI);
        }
    }
    stroke_silk(cr, W.silk, fmax(1.0, 0.16 * u), 0.95);
    cairo_destroy(cr);
    cairo_surface_flush(img);
    W.layer[0] = img;

    /* layer 1: the sticky spiral and the hub */
    img = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, isz, isz);
    cr = cairo_create(img);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_new_path(cr);
    double r0 = 2.6 * u, dr = 1.25 * u, rmax = R * 0.92;
    cplx prev = 0;
    for (int t = 0;; t++) {
        int j = t % NR;
        double r = r0 + t * dr / NR;
        if (r > rmax) break;
        cplx p = C + polar(fmin(r, len[j] * 0.94), ang[j]);
        if (t == 0) pt_move(cr, p);
        else {                                           /* a thread between two radials sags a little towards the hub */
            cplx mid = (prev + p) / 2, ctrl = C + (mid - C) * 0.93;
            cplx c1 = prev + (ctrl - prev) * (2.0 / 3.0), c2 = p + (ctrl - p) * (2.0 / 3.0);
            cairo_curve_to(cr, creal(c1), cimag(c1), creal(c2), cimag(c2), creal(p), cimag(p));
        }
        prev = p;
    }
    cairo_new_sub_path(cr);
    cairo_arc(cr, creal(C), cimag(C), 1.4 * u, 0, 2 * M_PI);
    cairo_new_sub_path(cr);
    cairo_arc(cr, creal(C), cimag(C), 2.1 * u, 0, 2 * M_PI);
    stroke_silk(cr, W.silk, fmax(0.9, 0.13 * u), 0.9);
    cairo_destroy(cr);
    cairo_surface_flush(img);
    W.layer[1] = img;
}

static void build(const Palette *pal)
{
    if (W.layer[0] && !memcmp(&W.silk, &pal->bg, sizeof W.silk)) return;
    free_layers();
    W.silk = pal->bg;                                    /* the web is spun in the outline colour */
    if (W.istext) build_text();
    else build_orb();
}

static double smooth(double t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

static void thread(cairo_t *cr, double x0, double y0, double x1, double y1, double alpha)
{
    cairo_new_path(cr);
    cairo_move_to(cr, x0, y0);
    cairo_line_to(cr, x1, y1);
    stroke_silk(cr, W.silk, fmax(1.0, 0.16 * W.u), alpha);
    cairo_new_path(cr);
    cairo_arc(cr, x1, y1, fmax(1.2, 0.28 * W.u), 0, 2 * M_PI);
    silk_rgba(cr, W.silk, alpha);
    cairo_fill(cr);
}

void paint_web(cairo_t *cr, const Sim *s, double ox, double oy, const Palette *pal)
{
    if (!W.ready || s->web_a <= 0.001) return;
    build(pal);
    if (!W.layer[0]) return;
    double a = s->web_a, u = s->u;
    cplx c = sim_web_center(s);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);

    if (W.istext) {
        double hw = W.w / 2, hh = W.h / 2;
        double cx = creal(c) - ox, cy = cimag(c) - oy;
        double ix = floor(cx - hw + 0.5), iy = floor(cy - hh + 0.5);     /* whole pixels: crisp silk */
        double reach = s->web_rx - ox - ix;                              /* how much of the text the silk has reached */
        if (reach > 0) {
            cairo_save(cr);
            cairo_rectangle(cr, ix, iy, fmin(reach, W.w), W.h);
            cairo_clip(cr);
            cairo_set_source_surface(cr, W.layer[0], ix, iy);
            cairo_paint_with_alpha(cr, a);
            cairo_restore(cr);
        }
        /* threads holding the text at both ends, drawn as far as the spider has got */
        double top = cy - hh + PAD;
        if (s->web_rx > creal(c) - hw) thread(cr, cx - hw + PAD, top + 0.5 * (W.h - 2 * PAD), cx - hw - 3 * u, top - 2.5 * u, a);
        if (s->web_rx > creal(c) + hw - 1) thread(cr, cx + hw - PAD, top + 0.5 * (W.h - 2 * PAD), cx + hw + 3 * u, top - 2.5 * u, a);
        /* the dragline: the spider hangs on it, from the sign (above) or from a point above it (sign below) */
        if (s->web_hang_k > 0.01) {
            double hx = creal(s->web_hang) - ox, hy = cimag(s->web_hang) - oy;
            double ax = hx, ay = hy - 6 * u;
            if (s->web_dy < 0) {
                ax = fmax(cx - hw + 2 * PAD, fmin(cx + hw - 2 * PAD, hx));
                ay = cy + hh - PAD - 1.2 * u;                   /* a little into the letters: it is fastened to them */
            }
            cplx rear = s->pos + s->sway + polar(3.3 * u, s->heading + M_PI);
            thread(cr, creal(rear) - ox, cimag(rear) - oy, ax, ay, a * s->web_hang_k);
        }
    } else {
        double size = orb_image(), half = size / 2;
        double cx = creal(c) - ox, cy = cimag(c) - oy;
        double ix = floor(cx - half + 0.5), iy = floor(cy - half + 0.5);
        double t = s->web_t;
        double r0 = half * smooth(t / 0.35);                             /* first the frame, then the spiral grows outwards */
        double r1 = (W.R * 1.05) * smooth((t - 0.2) / 0.8);
        for (int i = 0; i < 2; i++) {
            double r = i ? r1 : r0;
            if (r <= 0.5) continue;
            cairo_save(cr);
            cairo_new_path(cr);
            cairo_arc(cr, ix + half, iy + half, r, 0, 2 * M_PI);
            cairo_clip(cr);
            cairo_set_source_surface(cr, W.layer[i], ix, iy);
            cairo_paint_with_alpha(cr, a);
            cairo_restore(cr);
        }
    }
}
