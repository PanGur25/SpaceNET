/* gizmo - see gizmo.h. MIT License, see LICENSE.md. */
#include "gizmo.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef gizmo_vec2 vec2;
typedef gizmo_vec3 vec3;
typedef gizmo_quat quat;

#define PI 3.14159265359f
#define RING_SEGMENTS 64
#define CIRCLE_SEGMENTS 32

/* Handle proportions, in units of the gizmo size */
#define CONE_LENGTH     0.17f
#define CONE_RADIUS     0.068f
#define CUBE_HALF       0.055f
#define PLANE_CENTER    0.40f
#define PLANE_HALF      0.085f
#define SCALE_INNER     0.50f   /* cube position when arrows are shown as well */
#define VIEW_RING       1.20f

#define EDGE_ON_LIMIT   0.25f   /* |cos| between ring axis and view direction */
#define MIN_FACTOR      0.001f
#define PICK_ALPHA      0.3f    /* handles more faded than this ignore the mouse */

/* Position of each group in enum gizmo_op */
#define TRANSLATE_SHIFT 0
#define ROTATE_SHIFT    7
#define SCALE_SHIFT     11

/* ======================================================================== */
/*                                   math                                   */
/* ======================================================================== */

static vec2 v2(float x, float y) { vec2 r; r.x = x; r.y = y; return r; }
static vec3 v3(float x, float y, float z) { vec3 r; r.x = x; r.y = y; r.z = z; return r; }
static vec3 add(vec3 a, vec3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static vec3 sub(vec3 a, vec3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static vec3 mul(vec3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static vec3 madd(vec3 a, vec3 b, float s) { return add(a, mul(b, s)); }
static float dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float len(vec3 a) { return sqrtf(dot(a, a)); }
static vec3 cross(vec3 a, vec3 b)
{
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static vec3 norm(vec3 a)
{
    float l = len(a);
    return l > 0 ? mul(a, 1 / l) : a;
}
static vec3 any_perp(vec3 n)
{
    return norm(cross(n, fabsf(n.x) < 0.7f ? v3(1, 0, 0) : v3(0, 1, 0)));
}
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float smooth(float a, float b, float x)
{
    x = clampf((x - a) / (b - a), 0, 1);
    return x * x * (3 - 2 * x);
}
static float snap_to(float v, float step)
{
    return step > 0 ? floorf(v / step + 0.5f) * step : v;
}
static float get(vec3 v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }
static void set(vec3 *v, int i, float f)
{
    if (i == 0) v->x = f; else if (i == 1) v->y = f; else v->z = f;
}

gizmo_quat gizmo_quat_axis_angle(gizmo_vec3 axis, float radians)
{
    quat q;
    float s = sinf(radians * 0.5f);
    q.x = axis.x * s; q.y = axis.y * s; q.z = axis.z * s;
    q.w = cosf(radians * 0.5f);
    return q;
}

gizmo_quat gizmo_quat_mul(gizmo_quat a, gizmo_quat b)
{
    quat q;
    q.x = a.x * b.w + a.w * b.x + a.y * b.z - a.z * b.y;
    q.y = a.y * b.w + a.w * b.y + a.z * b.x - a.x * b.z;
    q.z = a.z * b.w + a.w * b.z + a.x * b.y - a.y * b.x;
    q.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    return q;
}

gizmo_vec3 gizmo_quat_rotate(gizmo_quat q, gizmo_vec3 v)
{
    vec3 u = v3(q.x, q.y, q.z);
    vec3 t = mul(cross(u, v), 2);
    return add(madd(v, t, q.w), cross(u, t));
}

static quat quat_norm(quat q)
{
    float l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (l < 1e-12f) { q.x = q.y = q.z = 0; q.w = 1; return q; }
    q.x /= l; q.y /= l; q.z /= l; q.w /= l;
    return q;
}

gizmo_transform gizmo_transform_identity(void)
{
    gizmo_transform t;
    t.position = v3(0, 0, 0);
    t.orientation.x = t.orientation.y = t.orientation.z = 0;
    t.orientation.w = 1;
    t.scale = v3(1, 1, 1);
    return t;
}

void gizmo_transform_to_matrix(const gizmo_transform *t, float m[16])
{
    vec3 x = mul(gizmo_quat_rotate(t->orientation, v3(1, 0, 0)), t->scale.x);
    vec3 y = mul(gizmo_quat_rotate(t->orientation, v3(0, 1, 0)), t->scale.y);
    vec3 z = mul(gizmo_quat_rotate(t->orientation, v3(0, 0, 1)), t->scale.z);
    m[0]  = x.x; m[1]  = x.y; m[2]  = x.z; m[3]  = 0;
    m[4]  = y.x; m[5]  = y.y; m[6]  = y.z; m[7]  = 0;
    m[8]  = z.x; m[9]  = z.y; m[10] = z.z; m[11] = 0;
    m[12] = t->position.x; m[13] = t->position.y; m[14] = t->position.z; m[15] = 1;
}

void gizmo_transform_from_matrix(gizmo_transform *t, const float m[16])
{
    vec3 x = v3(m[0], m[1], m[2]), y = v3(m[4], m[5], m[6]), z = v3(m[8], m[9], m[10]);
    quat q;
    float tr;

    t->position = v3(m[12], m[13], m[14]);
    t->scale = v3(len(x), len(y), len(z));
    if (dot(cross(x, y), z) < 0) { t->scale.x = -t->scale.x; x = mul(x, -1); } /* mirrored */

    x = norm(x);
    y = norm(sub(y, mul(x, dot(x, y))));
    z = cross(x, y);

    tr = x.x + y.y + z.z;
    if (tr > 0) {
        q.w = 1 + tr; q.x = y.z - z.y; q.y = z.x - x.z; q.z = x.y - y.x;
    } else if (x.x > y.y && x.x > z.z) {
        q.x = 1 + x.x - y.y - z.z; q.w = y.z - z.y; q.y = y.x + x.y; q.z = z.x + x.z;
    } else if (y.y > z.z) {
        q.y = 1 + y.y - x.x - z.z; q.w = z.x - x.z; q.x = y.x + x.y; q.z = z.y + y.z;
    } else {
        q.z = 1 + z.z - x.x - y.y; q.w = x.y - y.x; q.x = z.x + x.z; q.y = z.y + y.z;
    }
    t->orientation = quat_norm(q);
}

uint32_t gizmo_id(const char *name)
{
    uint32_t h = 0x811C9DC5u;
    for (; *name; ++name) { h ^= (unsigned char)*name; h *= 0x01000193u; }
    return h ? h : 1;
}

/* ======================================================================== */
/*                                draw list                                 */
/* ======================================================================== */

static int grow(void **data, int *cap, int need, size_t item)
{
    void *p;
    int n = *cap ? *cap : 256;
    if (need <= *cap) return 1;
    while (n < need) n *= 2;
    p = realloc(*data, (size_t)n * item);
    if (!p) return 0;
    *data = p;
    *cap = n;
    return 1;
}

static gizmo_cmd *push_cmd(gizmo *g, int type, const vec2 *pts, int count, gizmo_color color)
{
    gizmo_cmd *c;
    void *points = g->points, *cmds = g->cmds;
    int ok = grow(&points, &g->point_cap, g->point_count + count, sizeof *g->points) &&
             grow(&cmds, &g->cmd_cap, g->cmd_count + 1, sizeof *g->cmds);
    g->points = (vec2 *)points;
    g->cmds = (gizmo_cmd *)cmds;
    if (!ok) return NULL;
    c = &g->cmds[g->cmd_count++];
    memset(c, 0, sizeof *c);
    c->type = type;
    c->first = g->point_count;
    c->count = count;
    c->color = color;
    c->antialias = 1;
    memcpy(g->points + g->point_count, pts, (size_t)count * sizeof *pts);
    g->point_count += count;
    return c;
}

static void push_line(gizmo *g, const vec2 *p, int n, int closed, gizmo_color color, float thickness)
{
    gizmo_cmd *c = push_cmd(g, GIZMO_CMD_POLYLINE, p, n, color);
    if (c) { c->closed = closed; c->thickness = thickness; }
}

/* Convex polygon in any winding; emitted clockwise on screen. */
static void push_poly(gizmo *g, const vec2 *p, int n, gizmo_color color, int antialias)
{
    gizmo_cmd *c;
    float area = 0;
    int i;
    for (i = 1; i + 1 < n; ++i)
        area += (p[i].x - p[0].x) * (p[i + 1].y - p[0].y) - (p[i].y - p[0].y) * (p[i + 1].x - p[0].x);
    if (fabsf(area) < 1e-3f) return;
    c = push_cmd(g, GIZMO_CMD_POLYGON, p, n, color);
    if (!c) return;
    c->antialias = antialias;
    if (area < 0) {
        vec2 *q = g->points + c->first;
        for (i = 0; i < n / 2; ++i) { vec2 t = q[i]; q[i] = q[n - 1 - i]; q[n - 1 - i] = t; }
    }
}

/* ======================================================================== */
/*                               2D geometry                                */
/* ======================================================================== */

static float dist2d(vec2 a, vec2 b) { return hypotf(a.x - b.x, a.y - b.y); }

static float seg_dist(vec2 p, vec2 a, vec2 b)
{
    float dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy, t = 0;
    if (l > 0) t = clampf(((p.x - a.x) * dx + (p.y - a.y) * dy) / l, 0, 1);
    return dist2d(v2(a.x + dx * t, a.y + dy * t), p);
}

static float turn(vec2 o, vec2 a, vec2 b)
{
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

/* Distance to a convex polygon, 0 inside. */
static float poly_dist(vec2 p, const vec2 *q, int n)
{
    int i, pos = 0, neg = 0;
    float best = 1e30f;
    for (i = 0; i < n; ++i) {
        vec2 a = q[i], b = q[(i + 1) % n];
        float t = turn(a, b, p), d = seg_dist(p, a, b);
        if (t > 0) pos = 1;
        if (t < 0) neg = 1;
        if (d < best) best = d;
    }
    return n > 2 && !(pos && neg) ? 0 : best;
}

/* Andrew's monotone chain. Sorts p in place; out needs room for n + 1 points. */
static int convex_hull(vec2 *p, int n, vec2 *out)
{
    int i, j, k = 0, lower;
    for (i = 1; i < n; ++i) {
        vec2 t = p[i];
        for (j = i; j > 0 && (p[j - 1].x > t.x || (p[j - 1].x == t.x && p[j - 1].y > t.y)); --j)
            p[j] = p[j - 1];
        p[j] = t;
    }
    for (i = 0; i < n; ++i) {
        while (k >= 2 && turn(out[k - 2], out[k - 1], p[i]) <= 0) --k;
        out[k++] = p[i];
    }
    lower = k + 1;
    for (i = n - 2; i >= 0; --i) {
        while (k >= lower && turn(out[k - 2], out[k - 1], p[i]) <= 0) --k;
        out[k++] = p[i];
    }
    return k - 1;
}

/* ======================================================================== */
/*                                  camera                                  */
/* ======================================================================== */

static float clip_w(const gizmo *g, vec3 p)
{
    return g->vp[3] * p.x + g->vp[7] * p.y + g->vp[11] * p.z + g->vp[15];
}

static vec2 project(const gizmo *g, vec3 p)
{
    const float *m = g->vp;
    float w = clip_w(g, p);
    float x = (m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12]) / w;
    float y = (m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13]) / w;
    return v2(g->vx + (x * 0.5f + 0.5f) * g->vw, g->vy + (0.5f - y * 0.5f) * g->vh);
}

/* Unit direction from the camera towards p */
static vec3 view_dir(const gizmo *g, vec3 p)
{
    return g->ortho ? g->forward : norm(sub(p, g->eye));
}

static int ray_plane(const gizmo *g, vec3 ro, vec3 rd, vec3 p, vec3 n, vec3 *hit)
{
    float d = dot(rd, n), t;
    if (fabsf(d) < 1e-5f) return 0;
    t = dot(sub(p, ro), n) / d;
    if (!g->ortho && t <= 0) return 0;
    *hit = madd(ro, rd, t);
    return 1;
}

/* Parameter of the point on the line p + axis * s closest to the ray */
static int ray_axis(const gizmo *g, vec3 ro, vec3 rd, vec3 p, vec3 axis, float *s)
{
    vec3 w = sub(p, ro);
    float b = dot(axis, rd), denom = 1 - b * b, r;
    if (denom < 1e-5f) return 0;
    r = (b * dot(rd, w) - dot(axis, w)) / denom;
    if (!g->ortho && dot(rd, madd(w, axis, r)) <= 0) return 0;
    *s = r;
    return 1;
}

void gizmo_init(gizmo *g)
{
    static const gizmo_color x = { 0.910f, 0.282f, 0.365f, 1 };
    static const gizmo_color y = { 0.525f, 0.820f, 0.216f, 1 };
    static const gizmo_color z = { 0.278f, 0.541f, 0.949f, 1 };
    static const gizmo_color n = { 1, 1, 1, 0.9f };
    memset(g, 0, sizeof *g);
    g->style.size = 95;
    g->style.line_thickness = 2;
    g->style.circle_radius = 10;
    g->style.pick_tolerance = 6;
    g->style.inactive_alpha = 0.25f;
    g->style.show_text = 1;
    g->style.axis[0] = x;
    g->style.axis[1] = y;
    g->style.axis[2] = z;
    g->style.neutral = n;
}

void gizmo_free(gizmo *g)
{
    free(g->cmds);
    free(g->points);
    memset(g, 0, sizeof *g);
}

void gizmo_begin(gizmo *g, const gizmo_frame *f)
{
    const float *v = f->view, *p = f->proj;
    vec3 r0 = v3(v[0], v[4], v[8]), r1 = v3(v[1], v[5], v[9]), r2 = v3(v[2], v[6], v[10]);
    vec3 c0 = cross(r1, r2), c1 = cross(r2, r0), c2 = cross(r0, r1); /* inverse * det */
    float inv_det = 1 / dot(r0, c0), nx, ny;
    int i, j, k, down = f->mouse_down != 0;

    g->cmd_count = g->point_count = 0;

    for (i = 0; i < 4; ++i)
        for (j = 0; j < 4; ++j) {
            float s = 0;
            for (k = 0; k < 4; ++k) s += p[k * 4 + j] * v[i * 4 + k];
            g->vp[i * 4 + j] = s;
        }
    g->vx = f->x; g->vy = f->y; g->vw = f->w; g->vh = f->h;
    g->ortho = p[11] == 0;
    g->px_scale = fabsf(p[5]) * f->h * 0.5f * len(r1);

    c0 = mul(c0, inv_det); c1 = mul(c1, inv_det); c2 = mul(c2, inv_det);
    g->eye = mul(add(add(mul(c0, v[12]), mul(c1, v[13])), mul(c2, v[14])), -1);
    /* Does the camera look along -z or +z of view space? */
    g->forward = norm(mul(c2, (g->ortho ? p[10] : p[11]) < 0 ? -1.0f : 1.0f));

    g->prev_ray_o = g->ray_o;
    g->prev_ray_d = g->ray_d;
    g->prev_mouse = g->mouse;
    g->mouse = v2(f->mouse_x, f->mouse_y);

    /* Mouse ray, derived from clip x, y and w only: the depth range is irrelevant */
    nx = (f->mouse_x - f->x) / f->w * 2 - 1;
    ny = 1 - (f->mouse_y - f->y) / f->h * 2;
    if (g->ortho) {
        g->ray_o = add(g->eye, add(mul(c0, (nx - p[12]) / p[0]), mul(c1, (ny - p[13]) / p[5])));
        g->ray_d = g->forward;
    } else {
        float z = 1 / p[11];
        vec3 d = add(mul(c0, (nx - p[8] * z) / p[0]), mul(c1, (ny - p[9] * z) / p[5]));
        g->ray_o = g->eye;
        g->ray_d = norm(madd(d, c2, z));
    }

    /* All gizmos of the previous frame have voted: the winner is hot, and if the
       button went down on that frame, it gets the drag. */
    g->hot = g->candidate;
    memset(&g->grab, 0, sizeof g->grab);
    if (g->pressed && down && !f->cancel) g->grab = g->candidate;
    memset(&g->candidate, 0, sizeof g->candidate);
    g->candidate.score = 1e30f;

    g->pressed = down && !g->down && f->mouse_over;
    g->can_pick = f->mouse_over && (!down || g->pressed);
    g->down = down;
    g->cancel = f->cancel;
    if (!down || (g->drag.id && !g->drag.seen)) g->drag.id = 0;
    g->drag.seen = 0;
}

int gizmo_is_using(const gizmo *g) { return g->drag.id != 0; }
int gizmo_is_using_id(const gizmo *g, uint32_t id) { return id && g->drag.id == id; }
int gizmo_is_over(const gizmo *g) { return g->drag.id != 0 || g->candidate.id != 0; }

/* ======================================================================== */
/*                              handle layout                               */
/* ======================================================================== */

/* Where one gizmo sits this frame */
typedef struct layout {
    vec3 pos, dir;          /* origin; unit direction camera -> origin */
    vec2 center;
    float unit;             /* world length of style.size pixels */
    vec3 move[3], scale[3]; /* axes of the translate/rotate and scale groups */
    int ops;
} layout;

static int make_layout(const gizmo *g, const gizmo_transform *t, int ops, int mode, layout *l)
{
    float w = clip_w(g, t->position);
    int i;
    if (!(w > 1e-4f) || !(g->vw > 0) || !(g->vh > 0)) return 0;
    l->pos = t->position;
    l->dir = view_dir(g, t->position);
    l->center = project(g, t->position);
    l->unit = g->style.size * w / g->px_scale;
    l->ops = ops;
    for (i = 0; i < 3; ++i) {
        vec3 e = v3((float)(i == 0), (float)(i == 1), (float)(i == 2));
        l->scale[i] = gizmo_quat_rotate(t->orientation, e);
        l->move[i] = mode == GIZMO_WORLD ? e : l->scale[i];
    }
    return 1;
}

/* Axes pointing at the viewer and planes seen edge-on fade away */
static float axis_alpha(const layout *l, vec3 axis)
{
    return 1 - smooth(0.97f, 0.99f, fabsf(dot(axis, l->dir)));
}

static float plane_alpha(const layout *l, vec3 normal)
{
    return smooth(0.03f, 0.10f, fabsf(dot(normal, l->dir)));
}

static float scale_reach(const layout *l, int i)
{
    return (l->ops & (GIZMO_TRANSLATE_X << i)) ? SCALE_INNER : 1 - CUBE_HALF;
}

/* Silhouette of the pyramid at the tip of a translation axis */
static int cone_shape(const gizmo *g, const layout *l, int i, vec2 out[6])
{
    static const float sx[4] = { 1, 1, -1, -1 }, sy[4] = { 1, -1, -1, 1 };
    vec3 a = l->move[i], b = l->move[(i + 1) % 3], c = l->move[(i + 2) % 3];
    vec3 base = madd(l->pos, a, l->unit * (1 - CONE_LENGTH));
    float r = l->unit * CONE_RADIUS;
    vec2 p[5];
    int k;
    for (k = 0; k < 4; ++k) p[k] = project(g, madd(madd(base, b, r * sx[k]), c, r * sy[k]));
    p[4] = project(g, madd(l->pos, a, l->unit));
    return convex_hull(p, 5, out);
}

/* Silhouette of the cube at the tip of a scale axis */
static int cube_shape(const gizmo *g, const layout *l, int i, float factor, vec2 out[9])
{
    vec3 c = madd(l->pos, l->scale[i], l->unit * scale_reach(l, i) * factor);
    float h = l->unit * CUBE_HALF;
    vec2 p[8];
    int k;
    for (k = 0; k < 8; ++k) {
        vec3 q = madd(c, l->scale[0], k & 1 ? h : -h);
        q = madd(q, l->scale[1], k & 2 ? h : -h);
        p[k] = project(g, madd(q, l->scale[2], k & 4 ? h : -h));
    }
    return convex_hull(p, 8, out);
}

/* Quad in the plane whose normal is axis i */
static void plane_shape(const gizmo *g, const layout *l, const vec3 *axes, int i, float factor, vec2 out[4])
{
    vec3 a = axes[(i + 1) % 3], b = axes[(i + 2) % 3];
    float c = PLANE_CENTER * factor * l->unit, h = PLANE_HALF * l->unit;
    vec3 m = madd(madd(l->pos, a, c), b, c);
    out[0] = project(g, madd(madd(m, a, -h), b, -h));
    out[1] = project(g, madd(madd(m, a,  h), b, -h));
    out[2] = project(g, madd(madd(m, a,  h), b,  h));
    out[3] = project(g, madd(madd(m, a, -h), b,  h));
}

static vec2 ring_point(const gizmo *g, vec3 pos, vec3 u, vec3 v, float radius, float angle)
{
    return project(g, madd(madd(pos, u, cosf(angle) * radius), v, sinf(angle) * radius));
}

/* Ring i of the rotate group; 3 is the view ring */
static void ring_shape(const gizmo *g, const layout *l, int i, vec2 out[RING_SEGMENTS])
{
    vec3 n = i < 3 ? l->move[i] : l->dir, u = any_perp(n), v = cross(n, u);
    float r = l->unit * (i < 3 ? 1 : VIEW_RING);
    int k;
    for (k = 0; k < RING_SEGMENTS; ++k)
        out[k] = ring_point(g, l->pos, u, v, r, 2 * PI * k / RING_SEGMENTS);
}

/* ======================================================================== */
/*                                 picking                                  */
/* ======================================================================== */

/* Small solid handles win over planes, planes over axes, axes over rings */
enum { LAYER_CIRCLE, LAYER_TIP, LAYER_PLANE, LAYER_AXIS, LAYER_RING };

static void vote(gizmo *g, uint32_t id, int handle, int layer, float dist, float tolerance)
{
    float score = layer * 1000 + dist;
    if (dist > tolerance || score >= g->candidate.score) return;
    g->candidate.id = id;
    g->candidate.handle = handle;
    g->candidate.score = score;
}

static void pick(gizmo *g, uint32_t id, const layout *l)
{
    float tol = g->style.pick_tolerance;
    vec2 m = g->mouse, p[RING_SEGMENTS];
    int i, k, n, ops = l->ops;

    if (ops & (GIZMO_TRANSLATE_VIEW | GIZMO_SCALE_XYZ))
        vote(g, id, ops & GIZMO_TRANSLATE_VIEW ? GIZMO_TRANSLATE_VIEW : GIZMO_SCALE_XYZ, LAYER_CIRCLE,
             dist2d(m, l->center), g->style.circle_radius + 2);

    for (i = 0; i < 3; ++i) {
        if ((ops & (GIZMO_TRANSLATE_X << i)) && axis_alpha(l, l->move[i]) > PICK_ALPHA) {
            n = cone_shape(g, l, i, p);
            vote(g, id, GIZMO_TRANSLATE_X << i, LAYER_TIP, poly_dist(m, p, n), tol * 0.6f);
            if (!(ops & (GIZMO_SCALE_X << i))) /* otherwise the line belongs to the cube */
                vote(g, id, GIZMO_TRANSLATE_X << i, LAYER_AXIS,
                     seg_dist(m, l->center, project(g, madd(l->pos, l->move[i], l->unit))), tol);
        }
        if ((ops & (GIZMO_SCALE_X << i)) && axis_alpha(l, l->scale[i]) > PICK_ALPHA) {
            vec3 tip = madd(l->pos, l->scale[i], l->unit * scale_reach(l, i));
            n = cube_shape(g, l, i, 1, p);
            vote(g, id, GIZMO_SCALE_X << i, LAYER_TIP, poly_dist(m, p, n), tol * 0.6f);
            vote(g, id, GIZMO_SCALE_X << i, LAYER_AXIS, seg_dist(m, l->center, project(g, tip)), tol);
        }
        if (ops & (GIZMO_TRANSLATE_YZ << i)) {
            plane_shape(g, l, l->move, i, 1, p);
            if (plane_alpha(l, l->move[i]) > PICK_ALPHA)
                vote(g, id, GIZMO_TRANSLATE_YZ << i, LAYER_PLANE, poly_dist(m, p, 4), tol * 0.5f);
        } else if (ops & (GIZMO_SCALE_YZ << i)) {
            plane_shape(g, l, l->scale, i, 1, p);
            if (plane_alpha(l, l->scale[i]) > PICK_ALPHA)
                vote(g, id, GIZMO_SCALE_YZ << i, LAYER_PLANE, poly_dist(m, p, 4), tol * 0.5f);
        }
    }
    for (i = 0; i < 4; ++i) {
        float best = 1e30f;
        if (!(ops & (GIZMO_ROTATE_X << i))) continue;
        ring_shape(g, l, i, p);
        for (k = 0; k < RING_SEGMENTS; ++k) {
            float d = seg_dist(m, p[k], p[(k + 1) % RING_SEGMENTS]);
            if (d < best) best = d;
        }
        vote(g, id, GIZMO_ROTATE_X << i, LAYER_RING, best, tol);
    }
}

/* ======================================================================== */
/*                                dragging                                  */
/* ======================================================================== */

/* Index of the handle within its group of count handles, or -1 */
static int group_index(int handle, int shift, int count)
{
    int i;
    for (i = 0; i < count; ++i) if (handle == (1 << (shift + i))) return i;
    return -1;
}
static int translate_index(int handle) { return group_index(handle, TRANSLATE_SHIFT, 7); }
static int rotate_index(int handle) { return group_index(handle, ROTATE_SHIFT, 4); }
static int scale_index(int handle) { return group_index(handle, SCALE_SHIFT, 7); }

static void drag_start(gizmo *g, uint32_t id, int handle, const layout *l, const gizmo_transform *t)
{
    gizmo_drag *d = &g->drag;
    vec3 ro = g->prev_ray_o, rd = g->prev_ray_d; /* where the button went down */
    int rot = rotate_index(handle), scl = scale_index(handle);
    int linear = scl >= 0 ? scl : translate_index(handle), ok, i;

    memset(d, 0, sizeof *d);
    d->handle = handle;
    d->start = *t;
    d->mouse = g->prev_mouse;
    for (i = 0; i < 3; ++i) d->axes[i] = scl >= 0 ? l->scale[i] : l->move[i];
    if (scl >= 0) d->value[0] = d->value[1] = d->value[2] = 1;

    if (rot >= 0) {
        vec3 arm;
        d->normal = rot < 3 ? l->move[rot] : l->dir;
        d->edge_on = fabsf(dot(d->normal, l->dir)) < EDGE_ON_LIMIT;
        if (!d->edge_on) {
            ok = ray_plane(g, ro, rd, l->pos, d->normal, &d->hit);
            arm = sub(d->hit, l->pos);
        } else {
            /* The plane is useless for an edge-on ring: follow the mouse along
               the tangent at the point of the ring nearest to the viewer. */
            vec3 p;
            vec2 a, b;
            float dx, dy, dd;
            arm = norm(sub(mul(d->normal, dot(l->dir, d->normal)), l->dir));
            p = madd(l->pos, arm, l->unit);
            a = project(g, p);
            b = project(g, madd(p, cross(d->normal, arm), l->unit * 0.01f));
            dx = (b.x - a.x) * 100; dy = (b.y - a.y) * 100; /* pixels per radian */
            dd = dx * dx + dy * dy;
            ok = dd > 1e-6f;
            if (ok) d->tangent = v2(dx / dd, dy / dd);
        }
        if (len(arm) < l->unit * 1e-3f) ok = 0;
        d->u = norm(arm);
        d->v = cross(d->normal, d->u);
    } else if (linear < 3) {
        ok = ray_axis(g, ro, rd, l->pos, d->axes[linear], &d->grab);
    } else {
        d->normal = linear < 6 ? d->axes[linear - 3] : g->forward;
        ok = ray_plane(g, ro, rd, l->pos, d->normal, &d->hit);
        if (scl >= 0 && linear < 6) {
            d->u = norm(add(d->axes[(linear - 2) % 3], d->axes[(linear - 1) % 3]));
            d->grab = dot(sub(d->hit, l->pos), d->u);
        }
    }
    /* Scaling divides by this distance */
    if (scl >= 0 && d->grab < l->unit * 0.05f) d->grab = l->unit * 0.05f;
    if (ok) d->id = id;
}

static void drag_translate(gizmo *g, int h, gizmo_transform *t)
{
    gizmo_drag *d = &g->drag;
    int i;
    if (h < 3) {
        float s;
        if (!ray_axis(g, g->ray_o, g->ray_d, d->start.position, d->axes[h], &s)) return;
        d->value[h] = snap_to(s - d->grab, g->snap.translate);
    } else {
        vec3 hit;
        if (!ray_plane(g, g->ray_o, g->ray_d, d->start.position, d->normal, &hit)) return;
        hit = sub(hit, d->hit);
        for (i = 0; i < 3; ++i)
            if (i != h - 3) d->value[i] = snap_to(dot(hit, d->axes[i]), g->snap.translate);
    }
    t->position = d->start.position;
    for (i = 0; i < 3; ++i) t->position = madd(t->position, d->axes[i], d->value[i]);
}

static void drag_rotate(gizmo *g, gizmo_transform *t)
{
    gizmo_drag *d = &g->drag;
    if (d->edge_on) {
        d->angle = (g->mouse.x - d->mouse.x) * d->tangent.x + (g->mouse.y - d->mouse.y) * d->tangent.y;
    } else {
        vec3 hit;
        float raw, delta;
        if (!ray_plane(g, g->ray_o, g->ray_d, d->start.position, d->normal, &hit)) return;
        hit = sub(hit, d->start.position);
        raw = atan2f(dot(hit, d->v), dot(hit, d->u));
        delta = raw - d->raw_angle;
        if (delta > PI) delta -= 2 * PI;
        if (delta < -PI) delta += 2 * PI;
        d->raw_angle = raw;
        d->angle += delta;
    }
    d->value[0] = snap_to(d->angle, g->snap.rotate);
    t->orientation = quat_norm(gizmo_quat_mul(gizmo_quat_axis_angle(d->normal, d->value[0]),
                                              d->start.orientation));
}

static void drag_scale(gizmo *g, int h, gizmo_transform *t)
{
    gizmo_drag *d = &g->drag;
    float f;
    int i;
    if (h < 3) {
        if (!ray_axis(g, g->ray_o, g->ray_d, d->start.position, d->axes[h], &f)) return;
        f /= d->grab;
    } else if (h < 6) {
        vec3 hit;
        if (!ray_plane(g, g->ray_o, g->ray_d, d->start.position, d->normal, &hit)) return;
        f = dot(sub(hit, d->start.position), d->u) / d->grab;
    } else {
        f = 1 + ((g->mouse.x - d->mouse.x) - (g->mouse.y - d->mouse.y)) / g->style.size;
    }
    f = snap_to(f, g->snap.scale);
    if (f < MIN_FACTOR) f = g->snap.scale > 0 ? g->snap.scale : MIN_FACTOR;
    for (i = 0; i < 3; ++i) {
        if (h < 3 ? i != h : i == h - 3) continue;
        d->value[i] = f;
        set(&t->scale, i, get(d->start.scale, i) * f);
    }
}

static void drag_update(gizmo *g, gizmo_transform *t)
{
    int handle = g->drag.handle;
    if (g->cancel) {
        *t = g->drag.start;
        g->drag.id = 0;
    } else if (translate_index(handle) >= 0) {
        drag_translate(g, translate_index(handle), t);
    } else if (scale_index(handle) >= 0) {
        drag_scale(g, scale_index(handle), t);
    } else {
        drag_rotate(g, t);
    }
}

/* ======================================================================== */
/*                                 drawing                                  */
/* ======================================================================== */

typedef struct paint { gizmo_color color; float thickness; } paint;

static gizmo_color fade(gizmo_color c, float a) { c.a *= a; return c; }

static paint handle_paint(const gizmo *g, uint32_t id, int handle, gizmo_color c, float alpha)
{
    paint p;
    int active = g->drag.id == id && g->drag.handle == handle;
    int hot = !g->drag.id && g->can_pick && g->hot.id == id && g->hot.handle == handle;
    p.thickness = g->style.line_thickness;
    if (active || hot) {
        c.r += (1 - c.r) * 0.4f;
        c.g += (1 - c.g) * 0.4f;
        c.b += (1 - c.b) * 0.4f;
        c.a = 1;
        p.thickness += 1;
    }
    if (!active) c = fade(c, g->drag.id ? alpha * g->style.inactive_alpha : alpha);
    p.color = c;
    return p;
}

/* Swept angle, drawn under the rings */
static void draw_sector(gizmo *g, const layout *l, gizmo_color color)
{
    const gizmo_drag *d = &g->drag;
    float radius = l->unit * (d->handle == GIZMO_ROTATE_VIEW ? VIEW_RING : 1);
    float total = d->value[0], shown = clampf(total, -2 * PI, 2 * PI);
    vec2 p[RING_SEGMENTS / 2 + 3];
    int half, k, n = (int)(fabsf(shown) / (4 * PI) * RING_SEGMENTS) + 2;

    p[0] = l->center;
    for (half = 0; half < 2; ++half) { /* a sector is convex only up to 180 degrees */
        for (k = 0; k < n; ++k)
            p[k + 1] = ring_point(g, l->pos, d->u, d->v, radius,
                                  shown * 0.5f * ((float)half + (float)k / (n - 1)));
        push_poly(g, p, n + 1, fade(color, 0.25f), 0);
    }
    p[1] = ring_point(g, l->pos, d->u, d->v, radius, 0);
    push_line(g, p, 2, 0, fade(color, 0.6f), g->style.line_thickness);
    p[1] = ring_point(g, l->pos, d->u, d->v, radius, total);
    push_line(g, p, 2, 0, color, g->style.line_thickness);
}

static void draw_text(gizmo *g)
{
    static const char names[] = "XYZ";
    const gizmo_drag *d = &g->drag;
    gizmo_color white = { 1, 1, 1, 1 }, black = { 0, 0, 0, 0.8f };
    char text[sizeof(((gizmo_cmd *)0)->text)] = "";
    int rot = rotate_index(d->handle), scl = scale_index(d->handle);
    int h = scl >= 0 ? scl : translate_index(d->handle), i;
    size_t n = 0;
    vec2 p = v2(g->mouse.x + 18, g->mouse.y + 18), shadow = v2(p.x + 1, p.y + 1);
    gizmo_cmd *c;

    if (rot >= 0) {
        float deg = d->value[0] * 180 / PI;
        if (rot < 3) snprintf(text, sizeof text, "%c %+.1f\xC2\xB0", names[rot], deg);
        else snprintf(text, sizeof text, "%+.1f\xC2\xB0", deg);
    } else if (scl == 6) {
        snprintf(text, sizeof text, "x%.2f", d->value[0]);
    } else {
        for (i = 0; i < 3 && n < sizeof text; ++i) {
            if (h < 3 ? i != h : i == h - 3) continue;
            snprintf(text + n, sizeof text - n, scl >= 0 ? "%s%c x%.2f" : "%s%c %+.2f",
                     n ? "  " : "", names[i], d->value[i]);
            n = strlen(text);
        }
    }
    if ((c = push_cmd(g, GIZMO_CMD_TEXT, &shadow, 1, black)) != NULL) memcpy(c->text, text, sizeof text);
    if ((c = push_cmd(g, GIZMO_CMD_TEXT, &p, 1, white)) != NULL) memcpy(c->text, text, sizeof text);
}

/* Dot and line showing where the object came from */
static void draw_trail(gizmo *g, const layout *l)
{
    gizmo_color color = fade(g->style.neutral, 0.6f);
    vec2 p[12], line[2];
    int k;
    if (clip_w(g, g->drag.start.position) <= 1e-4f) return;
    line[0] = project(g, g->drag.start.position);
    line[1] = l->center;
    if (dist2d(line[0], line[1]) < 1) return;
    push_line(g, line, 2, 0, color, g->style.line_thickness);
    for (k = 0; k < 12; ++k)
        p[k] = v2(line[0].x + 3.5f * cosf(k * PI / 6), line[0].y + 3.5f * sinf(k * PI / 6));
    push_poly(g, p, 12, color, 1);
}

static void draw_plane(gizmo *g, uint32_t id, const layout *l, int i)
{
    int move = l->ops & (GIZMO_TRANSLATE_YZ << i);
    int handle = move ? move : l->ops & (GIZMO_SCALE_YZ << i);
    const vec3 *axes = move ? l->move : l->scale;
    float factor = 1;
    vec2 p[4];
    paint c;
    if (!handle) return;
    c = handle_paint(g, id, handle, g->style.axis[i], plane_alpha(l, axes[i]));
    if (c.color.a < 0.01f) return;
    if (!move && g->drag.id == id && g->drag.handle == handle)
        factor = clampf(g->drag.value[(i + 1) % 3], 0, 3);
    plane_shape(g, l, axes, i, factor, p);
    push_poly(g, p, 4, fade(c.color, 0.5f), 1);
    push_line(g, p, 4, 1, c.color, c.thickness * 0.75f);
}

static void draw_axis(gizmo *g, uint32_t id, const layout *l, int i)
{
    int move = l->ops & (GIZMO_TRANSLATE_X << i), scl = l->ops & (GIZMO_SCALE_X << i), n;
    vec2 line[2], p[9];
    paint c;
    line[0] = l->center;
    if (move) {
        c = handle_paint(g, id, move, g->style.axis[i], axis_alpha(l, l->move[i]));
        if (c.color.a >= 0.01f) {
            if (!scl) {
                line[1] = project(g, madd(l->pos, l->move[i], l->unit * (1 - CONE_LENGTH)));
                push_line(g, line, 2, 0, c.color, c.thickness);
            }
            n = cone_shape(g, l, i, p);
            push_poly(g, p, n, c.color, 1);
        }
    }
    if (scl) {
        c = handle_paint(g, id, scl, g->style.axis[i], axis_alpha(l, l->scale[i]));
        if (c.color.a >= 0.01f) {
            float factor = 1;
            /* The cube follows the mouse, but must not reach the camera */
            if (g->drag.id == id && scale_index(g->drag.handle) >= 0)
                factor = clampf(g->drag.value[i], 0, 3);
            line[1] = project(g, madd(l->pos, l->scale[i], l->unit * scale_reach(l, i) * factor));
            push_line(g, line, 2, 0, c.color, c.thickness);
            n = cube_shape(g, l, i, factor, p);
            push_poly(g, p, n, c.color, 1);
        }
    }
}

static void draw(gizmo *g, uint32_t id, const layout *l)
{
    const gizmo_style *s = &g->style;
    int dragging = g->drag.id == id && id, ops = l->ops, i, j, order[3] = { 0, 1, 2 };
    vec2 p[RING_SEGMENTS];
    paint c;

    if (dragging && (i = rotate_index(g->drag.handle)) >= 0)
        draw_sector(g, l, i < 3 ? s->axis[i] : s->neutral);
    for (i = 0; i < 4; ++i) {
        if (!(ops & (GIZMO_ROTATE_X << i))) continue;
        ring_shape(g, l, i, p);
        c = handle_paint(g, id, GIZMO_ROTATE_X << i, i < 3 ? s->axis[i] : s->neutral, 1);
        push_line(g, p, RING_SEGMENTS, 1, c.color, c.thickness);
    }
    if (dragging && translate_index(g->drag.handle) >= 0) draw_trail(g, l);
    for (i = 0; i < 3; ++i) draw_plane(g, id, l, i);

    /* Axes, farthest first, so that the near ones end up on top */
    for (i = 0; i < 2; ++i)
        for (j = 0; j < 2 - i; ++j)
            if (dot(l->move[order[j]], l->dir) < dot(l->move[order[j + 1]], l->dir)) {
                int t = order[j]; order[j] = order[j + 1]; order[j + 1] = t;
            }
    for (i = 0; i < 3; ++i) draw_axis(g, id, l, order[i]);

    if (ops & (GIZMO_TRANSLATE_VIEW | GIZMO_SCALE_XYZ)) {
        c = handle_paint(g, id, ops & GIZMO_TRANSLATE_VIEW ? GIZMO_TRANSLATE_VIEW : GIZMO_SCALE_XYZ,
                         s->neutral, 1);
        for (i = 0; i < CIRCLE_SEGMENTS; ++i) {
            float a = 2 * PI * i / CIRCLE_SEGMENTS;
            p[i] = v2(l->center.x + s->circle_radius * cosf(a), l->center.y + s->circle_radius * sinf(a));
        }
        push_line(g, p, CIRCLE_SEGMENTS, 1, c.color, c.thickness);
    }
    if (dragging && s->show_text) draw_text(g);
}

/* ======================================================================== */
/*                               entry points                               */
/* ======================================================================== */

int gizmo_manipulate(gizmo *g, uint32_t id, int ops, int mode, gizmo_transform *t)
{
    gizmo_transform before = *t;
    layout l;

    if (!id) return 0;
    if (g->drag.id == id) {
        g->drag.seen = 1;
        if (!(ops & g->drag.handle)) g->drag.id = 0; /* the handle was switched off */
    }
    if (!g->drag.id && g->grab.id == id && (ops & g->grab.handle) && make_layout(g, t, ops, mode, &l)) {
        drag_start(g, id, g->grab.handle, &l, t);
        g->drag.seen = 1;
    }
    if (g->drag.id == id) drag_update(g, t);

    if (make_layout(g, t, ops, mode, &l)) {
        if (g->can_pick && !g->drag.id) pick(g, id, &l);
        draw(g, id, &l);
    }
    return memcmp(&before, t, sizeof before) != 0;
}

int gizmo_manipulate_matrix(gizmo *g, uint32_t id, int ops, int mode, float m[16])
{
    gizmo_transform t;
    int changed;
    gizmo_transform_from_matrix(&t, m);
    changed = gizmo_manipulate(g, id, ops, mode, &t);
    if (changed) gizmo_transform_to_matrix(&t, m); /* untouched otherwise: no drift */
    return changed;
}
