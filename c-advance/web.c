/* ADVANCE: the spider's web.
 * A web is a PATH the spider walks along while it spins thread behind it:
 *   - an orb web (spokes, a few frame threads and a spiral), or
 *   - the text from the settings, written with thread (outlines of the letters, drawn with cairo).
 * Nothing here talks to X: web_build() makes the path, web_point() says where the spider is after walking
 * a given distance, web_paint() draws the thread that has been spun so far. */
#define _GNU_SOURCE
#include "spidereko.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ------------------------------------------------------------------ UTF-8 */
int utf8_next(const char **pp)
{
    const unsigned char *p = (const unsigned char *)*pp;
    int cp, n;
    if (!*p) return 0;
    if (*p < 0x80) { cp = *p; n = 1; }
    else if ((*p & 0xE0) == 0xC0) { cp = *p & 0x1F; n = 2; }
    else if ((*p & 0xF0) == 0xE0) { cp = *p & 0x0F; n = 3; }
    else if ((*p & 0xF8) == 0xF0) { cp = *p & 0x07; n = 4; }
    else return -1;
    for (int i = 1; i < n; i++) {
        if ((p[i] & 0xC0) != 0x80) return -1;          /* also stops at the terminating 0: no read past the end */
        cp = (cp << 6) | (p[i] & 0x3F);
    }
    if ((n == 2 && cp < 0x80) || (n == 3 && cp < 0x800) || (n == 4 && cp < 0x10000) || cp > 0x10FFFF ||
        (cp >= 0xD800 && cp <= 0xDFFF))
        return -1;                                      /* overlong forms, surrogates, out of range */
    *pp += n;
    return cp;
}

int utf8_chars(const char *s)
{
    int n = 0;
    while (utf8_next(&s) > 0) n++;
    return n;
}

int text_valid(const char *s)
{
    if (!s || strlen(s) >= WEBTEXT_BYTES) return 0;
    int n = 0;
    for (;;) {
        int cp = utf8_next(&s);
        if (cp == 0) return 1;
        if (cp < 0x20 || (cp >= 0x7f && cp < 0xa0) || cp == 0x2028 || cp == 0x2029) return 0;   /* controls, line breaks */
        if (cp < 0) return 0;
        if (++n > WEBTEXT_CHARS) return 0;
    }
}

/* Bengali has its own font; everything else uses the default sans-serif.
 * (cairo's simple text API does no shaping: Latin text and digits are exact, Bengali letters are drawn one by one,
 * so vowel signs and conjuncts are NOT combined the way a Bengali text renderer would.) */
const char *font_for_cp(int cp)
{
    return cp >= 0x0980 && cp <= 0x09ff ? "Noto Sans Bengali" : "sans-serif";
}

/* ------------------------------------------------------------------ path building */
#define WEB_MAX_POINTS 60000

static unsigned rng_state;
static double frand(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return (rng_state >> 8) / 16777216.0;
}

static void wadd(Web *w, double x, double y, int draw)
{
    if (w->n >= WEB_MAX_POINTS) return;
    if (w->n >= w->cap) {
        int cap = w->cap ? w->cap * 2 : 1024;
        WPt *p = realloc(w->pt, (size_t)cap * sizeof *p);
        if (!p) return;
        w->pt = p;
        w->cap = cap;
    }
    w->pt[w->n++] = (WPt){x, y, draw};
}

static void waddz(Web *w, cplx z, int draw) { wadd(w, creal(z), cimag(z), draw); }

void web_free(Web *w)
{
    free(w->pt);
    free(w->cum);
    memset(w, 0, sizeof *w);
}

static void build_orb(Web *w, cplx o, double u)
{
    enum { N = 10, TURNS = 4 };                      /* N must be even: spokes are drawn in pairs */
    double R = 15.0 * u, ang[N], rho[N], spin = frand() * 2 * M_PI;
    cplx rim[N];
    for (int i = 0; i < N; i++) {
        ang[i] = spin + 2 * M_PI * (i + 0.5 * (frand() - 0.5)) / N;      /* uneven, but still in order */
        rho[i] = R * (0.78 + 0.34 * frand());
        rim[i] = o + rho[i] * (cos(ang[i]) + I * sin(ang[i]));
    }
    waddz(w, o, 0);
    for (int i = 0; i < N; i += 2) {                 /* spoke, one frame thread, next spoke back to the hub */
        waddz(w, rim[i], 1);
        waddz(w, rim[i + 1], 1);
        waddz(w, o, 1);
    }
    int total = N * TURNS;                           /* the spiral, from the outside in */
    for (int j = 0; j < total; j++) {
        int k = j % N;
        double r = rho[k] * (0.93 - 0.80 * (double)j / total);
        waddz(w, o + r * (cos(ang[k]) + I * sin(ang[k])), j ? 1 : 0);   /* first point: walk out along a spoke */
    }
    waddz(w, o, 0);                                  /* and back to the hub */
}

/* The text as thread: letter outlines. Returns 0 when nothing could be drawn (empty text, no glyphs). */
static int build_text(Web *w, cplx o, double u, const char *text, double max_w, int below)
{
    cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_A8, 8, 8);
    cairo_t *cr = cairo_create(sf);
    cairo_set_tolerance(cr, 0.25);                   /* glyphs are laid out at size 100, then scaled down */
    double x = 0;
    for (const char *p = text;;) {
        const char *start = p;
        int cp = utf8_next(&p);
        if (cp <= 0) break;
        char ch[8];
        size_t len = (size_t)(p - start);
        memcpy(ch, start, len);
        ch[len] = 0;
        cairo_select_font_face(cr, font_for_cp(cp), CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 100);
        cairo_text_extents_t e;
        cairo_text_extents(cr, ch, &e);
        if (cp != ' ') {
            cairo_move_to(cr, x, 0);
            cairo_text_path(cr, ch);
        }
        x += (cp == ' ' ? 32.0 : e.x_advance + 5.0);
    }
    double ex0, ey0, ex1, ey1;
    cairo_path_extents(cr, &ex0, &ey0, &ex1, &ey1);
    if (!(ex1 > ex0) || !(ey1 > ey0)) {
        cairo_destroy(cr);
        cairo_surface_destroy(sf);
        return 0;
    }
    double s = 8.0 * u / 100.0;                      /* letter size: a bit bigger than the spider's body */
    if ((ex1 - ex0) * s > max_w) s = max_w / (ex1 - ex0);
    double tx = creal(o) - (ex0 + ex1) / 2 * s;
    double ty = below ? cimag(o) + 8.0 * u - ey0 * s : cimag(o) - 8.0 * u - ey1 * s;
    double ax = creal(o), ay = below ? cimag(o) + 8.0 * u : cimag(o) - 8.0 * u;   /* where the hanging thread is fixed */

    waddz(w, o, 0);
    wadd(w, ax, ay, 1);                              /* climb up (or down) to the text, spinning the hanging thread */
    cairo_path_t *path = cairo_copy_path_flat(cr);
    double fx = 0, fy = 0;
    for (int i = 0; i < path->num_data; i += path->data[i].header.length) {
        cairo_path_data_t *d = &path->data[i];
        switch (d->header.type) {
        case CAIRO_PATH_MOVE_TO:
            fx = d[1].point.x * s + tx;
            fy = d[1].point.y * s + ty;
            wadd(w, fx, fy, 2);                      /* a faint guide thread to the next letter */
            break;
        case CAIRO_PATH_LINE_TO:
            wadd(w, d[1].point.x * s + tx, d[1].point.y * s + ty, 1);
            break;
        case CAIRO_PATH_CLOSE_PATH:
            wadd(w, fx, fy, 1);
            break;
        default:
            break;
        }
    }
    cairo_path_destroy(path);
    cairo_destroy(cr);
    cairo_surface_destroy(sf);
    wadd(w, ax, ay, 2);                              /* back to the hanging thread, and down it to the resting place */
    waddz(w, o, 0);
    return w->n > 4;
}

static void finish(Web *w, cplx o, double u)
{
    w->cum = malloc((size_t)(w->n ? w->n : 1) * sizeof *w->cum);
    if (!w->cum) { w->n = 0; return; }
    double x0 = creal(o) - 10 * u, x1 = creal(o) + 10 * u, y0 = cimag(o) - 10 * u, y1 = cimag(o) + 10 * u;
    w->cum[0] = 0;
    for (int i = 0; i < w->n; i++) {
        if (i) w->cum[i] = w->cum[i - 1] + hypot(w->pt[i].x - w->pt[i - 1].x, w->pt[i].y - w->pt[i - 1].y);
        if (w->pt[i].x < x0) x0 = w->pt[i].x;
        if (w->pt[i].x > x1) x1 = w->pt[i].x;
        if (w->pt[i].y < y0) y0 = w->pt[i].y;
        if (w->pt[i].y > y1) y1 = w->pt[i].y;
    }
    w->total = w->n ? w->cum[w->n - 1] : 0;
    w->speed = fmax(45.0 * u, w->total / 14.0);      /* never longer than about 14 seconds of work */
    double pad = 2.0 * u;
    w->x0 = floor(x0 - pad); w->y0 = floor(y0 - pad);
    w->x1 = ceil(x1 + pad);  w->y1 = ceil(y1 + pad);
}

/* origin: where the spider hangs; max_w: widest text allowed; below: write the text under the spider (no room above) */
void web_build(Web *w, cplx origin, double u, const char *text, double max_w, int below)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    rng_state ^= (unsigned)ts.tv_nsec * 2654435761u + (unsigned)ts.tv_sec;
    web_free(w);
    if (text && *text && build_text(w, origin, u, text, max_w, below)) {
        w->text = 1;
    } else {
        web_free(w);                                 /* nothing (usable) to write: an ordinary web */
        build_orb(w, origin, u);
    }
    finish(w, origin, u);
}

cplx web_point(const Web *w, double d)
{
    if (!w || w->n <= 0 || !w->cum) return 0;
    if (d <= 0) return w->pt[0].x + I * w->pt[0].y;
    if (d >= w->total) return w->pt[w->n - 1].x + I * w->pt[w->n - 1].y;
    int lo = 1, hi = w->n - 1;                       /* first point whose cumulative length is above d */
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (w->cum[mid] > d) hi = mid;
        else lo = mid + 1;
    }
    double seg = w->cum[lo] - w->cum[lo - 1], t = seg > 0 ? (d - w->cum[lo - 1]) / seg : 1;
    return (w->pt[lo - 1].x + (w->pt[lo].x - w->pt[lo - 1].x) * t) +
           I * (w->pt[lo - 1].y + (w->pt[lo].y - w->pt[lo - 1].y) * t);
}

/* ------------------------------------------------------------------ painting */
/* Thread spun so far (the first d pixels of the path). alpha < 1 while the web fades away. ox, oy: world position
 * of the canvas top-left. Same look as the spider: a light thread with a darker edge, so it shows on any wallpaper. */
void web_paint(cairo_t *cr, const Web *w, double d, double u, double ox, double oy, const Palette *pal, double alpha)
{
    if (!w || w->n < 2 || !w->cum) return;
    double wt = fmax(1.0, 0.17 * u);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    for (int pass = 0; pass < 3; pass++) {           /* 0 = dark edge, 1 = light thread, 2 = faint guide threads */
        int want = pass == 2 ? 2 : 1, any = 0, have = 0;
        double lx = 0, ly = 0;
        cairo_new_path(cr);
        for (int i = 1; i < w->n; i++) {
            if (w->cum[i - 1] >= d) break;
            if (w->pt[i].draw != want) continue;
            double x0 = w->pt[i - 1].x, y0 = w->pt[i - 1].y, x1 = w->pt[i].x, y1 = w->pt[i].y;
            if (w->cum[i] > d) {
                double t = (d - w->cum[i - 1]) / (w->cum[i] - w->cum[i - 1]);
                x1 = x0 + (x1 - x0) * t;
                y1 = y0 + (y1 - y0) * t;
            }
            if (!have || fabs(lx - x0) > 1e-6 || fabs(ly - y0) > 1e-6) cairo_move_to(cr, x0 - ox, y0 - oy);
            cairo_line_to(cr, x1 - ox, y1 - oy);
            lx = x1; ly = y1; have = 1; any = 1;
        }
        if (!any) continue;
        if (pass == 0) { cairo_set_source_rgba(cr, pal->fg.r, pal->fg.g, pal->fg.b, 0.55 * alpha); cairo_set_line_width(cr, wt + 1.6); }
        else if (pass == 1) { cairo_set_source_rgba(cr, pal->bg.r, pal->bg.g, pal->bg.b, 0.95 * alpha); cairo_set_line_width(cr, wt); }
        else { cairo_set_source_rgba(cr, pal->bg.r, pal->bg.g, pal->bg.b, 0.35 * alpha); cairo_set_line_width(cr, fmax(1.0, wt * 0.8)); }
        cairo_stroke(cr);
    }
}
