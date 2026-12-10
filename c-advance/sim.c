/* The spider's body and legs: pure maths, no X or Cairo in here.
 * Units: pixels for positions; one "body unit" u = 5 px * size. */
#include "spidereko.h"
#include <math.h>
#include <string.h>

#define WAKE_DIST       12.0
#define HIP_SIDE_OFFSET 0.55
#define WEB_ORB_SECS    5.0      /* time to weave an orb web                                   */
#define WEB_LEAD        4.0      /* body units the spider reaches ahead of itself while writing */
#define WEB_FADE_IN     0.20     /* seconds                                                    */
#define WEB_FADE_OUT    0.45

static const double LEG_HX[4]  = {0.90, 0.35, -0.25, -0.85};
static const double LEG_ANG[4] = {35.0, 75.0, 112.0, 150.0};

static double wrap_angle(double a)
{
    a = fmod(a + M_PI, 2 * M_PI);
    if (a < 0) a += 2 * M_PI;
    return a - M_PI;
}

static double smoothstep(double t) { return t * t * (3 - 2 * t); }
static cplx polar(double r, double ang) { return r * (cos(ang) + I * sin(ang)); }
static double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static void apply_size(Sim *s)
{
    double u = s->u = 5.0 * s->cfg->size;
    s->L1 = 3.0 * u;                     /* thigh */
    s->L2 = 4.4 * u;                     /* shin  */
    s->rest_radius = 5.2 * u;
    s->max_reach = (s->L1 + s->L2) * 0.995;
    s->arrive_r = 0.6 * u;
    s->turn_min = 2.0 * u;               /* closer than this to its spot it stops steering towards it */
    s->look_min = 2.0 * u;               /* pointer closer than this: keep the heading (no spinning)   */
    s->sit_dist = (6.6 + 1.2) * u;       /* body centre -> pointer when sitting just above it          */
    s->window_size = (int)(19 * u) + 8;
    for (int i = 0; i < 8; i++) s->legs[i].hx = LEG_HX[i % 4] * u;
}

static void place_hips(Sim *s)
{
    cplx f = polar(1, s->heading), n = f * I;
    for (int i = 0; i < 8; i++) {
        Leg *l = &s->legs[i];
        l->hip = s->pos + f * l->hx + n * (l->side * HIP_SIDE_OFFSET * s->u);
        double a = l->angle + s->wig * sin(s->time * 5.0 + i * 1.7);      /* wig = 0 except while weaving an orb web */
        l->rest = l->hip + polar(s->rest_radius * s->curl, s->heading + l->side * a);
    }
}

void sim_init(Sim *s, const Cfg *cfg, cplx start)
{
    memset(s, 0, sizeof *s);
    s->cfg = cfg;
    s->pos = start;
    s->heading = M_PI;
    s->web_rx = -1e9;
    s->curl = 1.0;
    s->state = CHASE;
    for (int i = 0; i < 8; i++) {
        Leg *l = &s->legs[i];
        int side = i < 4 ? -1 : 1, j = i % 4;
        l->side = side;
        l->angle = LEG_ANG[j] * M_PI / 180.0;
        l->group = (j + (side < 0 ? 0 : 1)) % 2;
        l->dur = 0.1;
    }
    apply_size(s);
    place_hips(s);
    for (int i = 0; i < 8; i++) {
        Leg *l = &s->legs[i];
        l->foot = l->src = l->dst = l->rest;
    }
}

void sim_set_size(Sim *s)
{
    apply_size(s);
    place_hips(s);
    for (int i = 0; i < 8; i++) {
        Leg *l = &s->legs[i];
        l->foot = l->src = l->dst = l->rest;
        l->stepping = 0;
        l->t = 0;
    }
}

void sim_wake(Sim *s)
{
    if (s->state != CHASE) {               /* asleep, or weaving / hanging on a web */
        s->state = CHASE;
        s->idle_t = 0;
    }
}

/* ------------------------------------------------------------------ the web */
void sim_set_web(Sim *s, int kind, double half_w, double dx, double dy)
{
    s->web_kind = kind;
    s->web_hw = half_w;
    s->web_req_dx = dx;
    s->web_req_dy = dy;
}

static void web_reset(Sim *s)
{
    s->web_phase = s->web_kind == WEB_TEXT ? 0 : 1;      /* text: first walk to where the writing starts */
    s->web_t = 0;
    s->web_rx = -1e9;
    s->web_hang_k = 0;
    s->web_dx = s->web_req_dx;
    s->web_dy = s->web_req_dy;
}

void sim_web_restart(Sim *s)                             /* the text changed: weave it again */
{
    if (s->state == WEAVE) web_reset(s);
}

int sim_web_visible(const Sim *s) { return s->web_a > 0.001; }

cplx sim_web_center(const Sim *s)
{
    return s->web_kind == WEB_TEXT ? s->web_hang + s->web_dx + I * s->web_dy : s->web_hang;
}

static void weave_begin(Sim *s, cplx hang)
{
    s->state = WEAVE;
    s->web_hang = hang;
    web_reset(s);
}

/* where the spider wants to be while it weaves: the start of the line, a little ahead of itself, or home */
static cplx web_goal(const Sim *s)
{
    if (s->web_kind == WEB_TEXT && s->web_phase < 2) {
        cplx c = sim_web_center(s);
        double left = creal(c) - s->web_hw, right = creal(c) + s->web_hw;
        if (s->web_phase == 0) return (left - 1.0 * s->u) + I * cimag(c);
        double x = fmin(creal(s->pos) + WEB_LEAD * s->u, right + 2.0 * s->u);
        return x + I * cimag(c);
    }
    return s->web_hang;
}

static void weave_progress(Sim *s, double dt)
{
    double u = s->u;
    if (s->web_kind == WEB_TEXT) {
        cplx c = sim_web_center(s);
        double left = creal(c) - s->web_hw, right = creal(c) + s->web_hw;
        if (s->web_phase == 0 && cabs(s->pos - web_goal(s)) < 1.5 * u) s->web_phase = 1;
        if (s->web_phase == 1) {                          /* the silk reaches as far as the spider has walked */
            double rx = creal(s->pos) + 1.5 * u;
            if (rx > s->web_rx) s->web_rx = rx;
            s->web_t = clamp01((s->web_rx - left) / fmax(right - left, 1.0));
            if (creal(s->pos) >= right - 0.5 * u) {
                s->web_phase = 2;
                s->web_t = 1;
                s->web_rx = 1e9;
            }
        }
    } else if (s->web_phase == 1) {
        s->web_t += dt / WEB_ORB_SECS;
        if (s->web_t >= 1) { s->web_t = 1; s->web_phase = 2; }
    }
}

cplx sim_anchor_for(const Sim *s, cplx look)
{
    return look - I * s->sit_dist * (1.0 + 2.0 * s->cfg->lift / 100.0);
}

void sim_leg_joints(const Sim *s, const Leg *leg, cplx *hip_o, cplx *knee_o, cplx *foot_o)
{
    cplx hip = leg->hip, v = leg->foot - hip;
    double d = cabs(v);
    double lo = fabs(s->L1 - s->L2) + 1e-3, hi = s->max_reach;
    if (d < 1e-6) { v = polar(1, s->heading); d = 1.0; }
    v = v / d * fmin(fmax(d, lo), hi);
    d = cabs(v);
    double a = (s->L1 * s->L1 - s->L2 * s->L2 + d * d) / (2 * d);
    double h = sqrt(fmax(s->L1 * s->L1 - a * a, 0.0));
    if (leg->stepping) h *= 1.0 + 0.35 * sin(M_PI * leg->t);       /* the knee lifts while stepping */
    cplx dir = v / d, base = hip + dir * a;
    cplx k1 = base + dir * I * h, k2 = base - dir * I * h;
    *hip_o = hip;
    *knee_o = cabs(k1 - s->pos) > cabs(k2 - s->pos) ? k1 : k2;      /* the knee bends away from the body */
    *foot_o = hip + v;
}

static cplx landing(const Sim *s, const Leg *l, double remaining, double trigger, cplx forward)
{
    cplx land = l->rest + s->vel * remaining + forward * trigger * 0.6;
    cplx future_hip = l->hip + s->vel * remaining;
    cplx off = land - future_hip;
    double limit = s->max_reach * 0.92;
    if (cabs(off) > limit) land = future_hip + off / cabs(off) * limit;
    return land;
}

static void walk_legs(Sim *s, double dt, double speed)
{
    int moving = speed > 30.0;
    double radius = s->rest_radius;
    double trigger = radius * (moving ? 0.45 : 0.12);
    double dur = s->state == CHASE ? fmax(0.045, fmin(0.12, 0.9 * radius / fmax(speed, 1.0))) : 0.25;
    cplx forward = moving ? s->vel / speed : 0;
    int airborne = 0;                               /* bit g set = a leg of group g is in the air */
    for (int i = 0; i < 8; i++)
        if (s->legs[i].stepping) airborne |= 1 << s->legs[i].group;
    for (int i = 0; i < 8; i++) {
        Leg *l = &s->legs[i];
        if (l->stepping) {
            l->t += dt / l->dur;
            if (l->t >= 1.0) {
                l->t = 1.0;
                l->stepping = 0;
                l->foot = l->dst;
            } else {
                l->dst = landing(s, l, (1.0 - l->t) * l->dur, trigger, forward);
                l->foot = l->src + (l->dst - l->src) * smoothstep(l->t);
            }
            continue;
        }
        int too_far = cabs(l->foot - l->hip) > s->max_reach * 0.97;
        if ((cabs(l->foot - l->rest) > trigger || too_far) &&
            (too_far || !(airborne & (1 << (1 - l->group))))) {
            l->src = l->foot;
            l->dst = landing(s, l, dur, trigger, forward);
            l->t = 0;
            l->dur = dur;
            l->stepping = 1;
            airborne |= 1 << l->group;
        }
    }
}

void sim_step(Sim *s, double dt, cplx target, cplx look)
{
    const Cfg *cfg = s->cfg;
    s->time += dt;

    if (s->state != CHASE && cabs(target - s->anchor) > WAKE_DIST) {     /* the pointer moved: wake up / leave the web */
        s->state = CHASE;
        s->idle_t = 0;
    }
    int weaving = s->state == WEAVE;
    if (weaving) weave_progress(s, dt);
    cplx goal = weaving ? web_goal(s) : target;             /* what the spider walks to */
    cplx to_t = goal - s->pos;
    double dist = cabs(to_t);
    int awake = s->state != SLEEP;

    int have_h = 0;
    double want_h = 0;
    if (dist > s->turn_min) {
        want_h = atan2(cimag(to_t), creal(to_t));
        have_h = 1;
    } else if (cabs(look - s->pos) > s->look_min) {
        cplx tl = look - s->pos;
        want_h = atan2(cimag(tl), creal(tl));
        have_h = 1;
    }
    int facing = !have_h || fabs(wrap_angle(want_h - s->heading)) < 0.25;

    cplx want = 0;
    if (awake && dist > s->arrive_r) {
        double gap = dist - s->arrive_r;
        want = to_t / dist * fmin(cfg->speed, gap * 5.0 + 20.0);
    }
    s->vel += (want - s->vel) * fmin(1.0, (awake ? 10.0 : 14.0) * dt);
    s->pos += s->vel * dt;
    double speed = cabs(s->vel);

    if (s->state == CHASE) {
        if (dist <= s->arrive_r + 2 && speed < 25.0 && facing) {
            s->idle_t += dt;
            if (s->idle_t >= cfg->idle) {
                s->anchor = target;
                if (cfg->web) weave_begin(s, target);       /* advance: weave a web instead of sleeping */
                else s->state = SLEEP;
            }
        } else {
            s->idle_t = 0;
        }
    }

    if (awake && have_h) {
        double max_turn = 7.0 * dt;
        s->heading += fmax(-max_turn, fmin(max_turn, wrap_angle(want_h - s->heading)));
        s->heading = wrap_angle(s->heading);
    }

    double curl_goal = s->state == SLEEP ? 0.45 : 1.0;
    s->curl += (curl_goal - s->curl) * fmin(1.0, 3.0 * dt);

    weaving = s->state == WEAVE;                            /* (it may have just begun) */
    double hang = weaving && s->web_phase == 2 ? 1.0 : 0.0;
    s->web_hang_k += (hang - s->web_hang_k) * fmin(1.0, 3.0 * dt);
    double fidget = weaving && s->web_kind == WEB_ORB && s->web_phase == 1 ? 0.28 : 0.0;
    s->wig += (fidget - s->wig) * fmin(1.0, 4.0 * dt);
    s->sway = s->web_hang_k * (0.35 * s->u * sin(s->time * 0.8) + I * 0.2 * s->u * sin(s->time * 1.6 + 1.0));
    if (weaving && (s->web_kind == WEB_ORB || s->web_phase >= 1)) s->web_a = fmin(1.0, s->web_a + dt / WEB_FADE_IN);
    else if (!weaving) {
        s->web_a = fmax(0.0, s->web_a - dt / WEB_FADE_OUT);
        if (s->web_a <= 0) { s->web_phase = 0; s->web_t = 0; s->web_rx = -1e9; }
    }

    place_hips(s);
    walk_legs(s, dt, speed);
}

int sim_settled(const Sim *s)
{
    return s->state == SLEEP && s->curl < 0.47 && cabs(s->vel) < 1.0 && sim_calm(s);
}

int sim_calm(const Sim *s)
{
    if (cabs(s->vel) >= 5.0) return 0;
    for (int i = 0; i < 8; i++)
        if (s->legs[i].stepping) return 0;
    return 1;
}
