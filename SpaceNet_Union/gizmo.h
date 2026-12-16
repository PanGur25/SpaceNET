/* gizmo - immediate-mode 3D transform gizmo in plain C99.
 *
 * A C rewrite of the ideas in tinygizmo (public domain, Dimitri Diakopoulos),
 * with screen-space handles in the spirit of ImGuizmo. No dependencies, no
 * rendering: every frame the library produces a list of 2D polygons, polylines
 * and labels in pixels. nk_gizmo.h draws that list through Nuklear.
 *
 * Conventions: matrices are column-major float[16] (OpenGL layout), vectors are
 * columns, screen origin is top-left. Right- and left-handed views, perspective
 * and orthographic projections and any depth range all work.
 *
 * Per frame:
 *     gizmo_begin(&g, &frame);
 *     gizmo_manipulate(&g, gizmo_id("crate"), GIZMO_TRANSLATE, GIZMO_LOCAL, &t);
 *     ... draw g.cmds ...
 *
 * Copyright (c) 2026 PanGur. This copy is a part of the editor and is
 * distributed under the MIT License, see LICENSE.md.
 */
#ifndef GIZMO_H
#define GIZMO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct gizmo_vec2 { float x, y; } gizmo_vec2;
typedef struct gizmo_vec3 { float x, y, z; } gizmo_vec3;
typedef struct gizmo_quat { float x, y, z, w; } gizmo_quat;
typedef struct gizmo_color { float r, g, b, a; } gizmo_color;

/* Applied as scale, then rotation, then translation. */
typedef struct gizmo_transform {
    gizmo_vec3 position;
    gizmo_quat orientation;
    gizmo_vec3 scale;
} gizmo_transform;

/* Which handles to show. Combine freely. A single bit also names one handle. */
enum gizmo_op {
    GIZMO_TRANSLATE_X    = 1 << 0,
    GIZMO_TRANSLATE_Y    = 1 << 1,
    GIZMO_TRANSLATE_Z    = 1 << 2,
    GIZMO_TRANSLATE_YZ   = 1 << 3,
    GIZMO_TRANSLATE_ZX   = 1 << 4,
    GIZMO_TRANSLATE_XY   = 1 << 5,
    GIZMO_TRANSLATE_VIEW = 1 << 6,   /* white circle: move parallel to the screen */
    GIZMO_ROTATE_X       = 1 << 7,
    GIZMO_ROTATE_Y       = 1 << 8,
    GIZMO_ROTATE_Z       = 1 << 9,
    GIZMO_ROTATE_VIEW    = 1 << 10,  /* outer white ring: rotate around the view axis */
    GIZMO_SCALE_X        = 1 << 11,
    GIZMO_SCALE_Y        = 1 << 12,
    GIZMO_SCALE_Z        = 1 << 13,
    GIZMO_SCALE_YZ       = 1 << 14,
    GIZMO_SCALE_ZX       = 1 << 15,
    GIZMO_SCALE_XY       = 1 << 16,
    GIZMO_SCALE_XYZ      = 1 << 17,  /* white circle: uniform scale */

    GIZMO_TRANSLATE = 0x7F,
    GIZMO_ROTATE    = GIZMO_ROTATE_X | GIZMO_ROTATE_Y | GIZMO_ROTATE_Z,
    GIZMO_SCALE     = 0x7F << 11,
    /* Everything at once. The planes and the circle translate here, because
       the scale versions would sit in exactly the same place. */
    GIZMO_UNIVERSAL = GIZMO_TRANSLATE | GIZMO_ROTATE
                    | GIZMO_SCALE_X | GIZMO_SCALE_Y | GIZMO_SCALE_Z
};

/* Axes for translation and rotation. Scaling is always local. */
enum gizmo_mode { GIZMO_LOCAL, GIZMO_WORLD };

typedef struct gizmo_style {
    float size;             /* axis length and ring radius, pixels */
    float line_thickness;
    float circle_radius;    /* centre circle, pixels */
    float pick_tolerance;   /* how far from a line the mouse still grabs it, pixels */
    float inactive_alpha;   /* opacity of the other handles during a drag */
    int   show_text;        /* label with the current change during a drag */
    gizmo_color axis[3];    /* X, Y, Z */
    gizmo_color neutral;    /* centre circle and view ring */
} gizmo_style;

/* Snapping steps; 0 disables. Steps count from where the drag began. */
typedef struct gizmo_snap {
    float translate;        /* world units */
    float rotate;           /* radians */
    float scale;            /* step of the scale factor, 0.1 = 10% */
} gizmo_snap;

/* ---- output ---- */

enum gizmo_cmd_type { GIZMO_CMD_POLYGON, GIZMO_CMD_POLYLINE, GIZMO_CMD_TEXT };

typedef struct gizmo_cmd {
    int type;
    int first, count;       /* range in gizmo.points; polygons are convex and
                               clockwise on screen; text uses one point */
    int closed;             /* polyline: join the last point to the first */
    int antialias;          /* polygon: 0 when it shares an edge with another */
    float thickness;
    gizmo_color color;
    char text[48];          /* UTF-8 */
} gizmo_cmd;

/* ---- input ---- */

typedef struct gizmo_frame {
    const float *view;      /* world -> view; only read during gizmo_begin */
    const float *proj;      /* view -> clip */
    float x, y, w, h;       /* viewport, pixels */
    float mouse_x, mouse_y; /* same space as the viewport */
    int mouse_down;         /* left button is held */
    int mouse_over;         /* viewport is under the mouse, not covered by UI */
    int cancel;             /* abort the drag and restore the starting transform */
} gizmo_frame;

/* ---- context ---- */

typedef struct gizmo_hit { uint32_t id; int handle; float score; } gizmo_hit;

typedef struct gizmo_drag {
    uint32_t id;            /* 0: no drag */
    int handle, seen;
    gizmo_transform start;
    gizmo_vec3 axes[3];     /* manipulation frame, fixed for the whole drag */
    gizmo_vec3 normal;      /* drag plane normal or rotation axis */
    gizmo_vec3 hit;         /* world point under the mouse at the start */
    gizmo_vec3 u, v;        /* rotation: zero-angle direction and its +90 */
    gizmo_vec2 mouse;
    gizmo_vec2 tangent;     /* rotation of an edge-on ring: radians per pixel */
    int edge_on;
    float grab;             /* axis parameter at the start */
    float raw_angle;        /* last measured angle */
    float angle;            /* unwrapped total */
    float value[3];         /* applied change, for labels and feedback */
} gizmo_drag;

typedef struct gizmo {
    /* settings, change at any time */
    gizmo_style style;
    gizmo_snap snap;

    /* output of the current frame */
    gizmo_cmd *cmds;
    int cmd_count;
    gizmo_vec2 *points;
    int point_count;

    /* internal */
    int cmd_cap, point_cap;
    float vp[16];
    float vx, vy, vw, vh;
    float px_scale;
    int ortho;
    gizmo_vec3 eye, forward;
    gizmo_vec3 ray_o, ray_d, prev_ray_o, prev_ray_d;
    gizmo_vec2 mouse, prev_mouse;
    int down, pressed, can_pick, cancel;
    gizmo_hit hot, candidate, grab;
    gizmo_drag drag;
} gizmo;

void gizmo_init(gizmo *g);          /* overwrites *g with defaults */
void gizmo_free(gizmo *g);

void gizmo_begin(gizmo *g, const gizmo_frame *frame);

/* Both return 1 when the transform changed during this call. Several gizmos may
   be shown at once: only the best handle under the mouse reacts. */
int  gizmo_manipulate(gizmo *g, uint32_t id, int ops, int mode, gizmo_transform *t);
int  gizmo_manipulate_matrix(gizmo *g, uint32_t id, int ops, int mode, float m[16]);

/* Call after this frame's gizmo_manipulate calls. */
int  gizmo_is_over(const gizmo *g);          /* mouse is on a handle, or dragging */
int  gizmo_is_using(const gizmo *g);         /* a drag is in progress */
int  gizmo_is_using_id(const gizmo *g, uint32_t id);

uint32_t gizmo_id(const char *name);         /* FNV-1a hash, never 0 */

gizmo_transform gizmo_transform_identity(void);
void gizmo_transform_to_matrix(const gizmo_transform *t, float m[16]);
void gizmo_transform_from_matrix(gizmo_transform *t, const float m[16]); /* drops shear */
gizmo_quat gizmo_quat_axis_angle(gizmo_vec3 unit_axis, float radians);
gizmo_quat gizmo_quat_mul(gizmo_quat a, gizmo_quat b);                   /* b first */
gizmo_vec3 gizmo_quat_rotate(gizmo_quat q, gizmo_vec3 v);

#ifdef __cplusplus
}
#endif
#endif /* GIZMO_H */
