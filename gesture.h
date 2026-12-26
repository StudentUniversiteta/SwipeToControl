#pragma once
#include <stdbool.h>
#include <math.h>

enum { Left = 1, Right = 2 };
typedef enum { Idle, Waiting, Tracking, Rejected, Matched } Phase;
typedef struct { int id; float x,y; } Contact;
typedef struct { Phase phase; double start; Contact a,b; int direction; } Gesture;

static inline Phase swipe(Gesture *g, int edges, double t, int n, Contact a, Contact b) {
    if (!n) return g->phase = Idle;
    if (g->phase == Matched || g->phase == Rejected) return g->phase;
    if (n > 2) goto reject;
    if (n == 2 && a.id > b.id) { Contact p=a; a=b; b=p; }
    if (g->phase == Idle) {
        g->start = t;
        // The leading finger can enter first and travel inward before
        // the trailing finger reaches the surface.
        g->a = a;
        g->phase = Waiting;
    }
    double elapsed = t - g->start;
    if (elapsed < 0 || elapsed > .55) goto reject;
    if (g->phase == Waiting) {
        if (elapsed > .16) goto reject;
        if (n == 1) {
            if (!(((edges & Right) && g->a.x >= .65f) ||
                  ((edges & Left) && g->a.x <= .35f))) goto reject;
            return Waiting;
        }
        Contact first = g->a;
        bool right = (edges & Right) && first.x >= .65f;
        bool left = (edges & Left) && first.x <= .35f;
        float lo = fminf(a.x,b.x), hi = fmaxf(a.x,b.x);
        if (right && lo >= .65f && fmaxf(hi,first.x) >= .86f) g->direction = -1;
        else if (left && hi <= .35f && fminf(lo,first.x) <= .14f) g->direction = 1;
        else goto reject;
        g->a = a;
        g->b = b;
        // Credit a small head start, but still require both fingers to move.
        Contact *lead = first.id == a.id ? &g->a : &g->b;
        if (lead->id == first.id && fabsf(lead->y-first.y) < .04f) {
            float advance = (lead->x-first.x)*g->direction;
            if (advance > 0) lead->x -= g->direction*fminf(.03f,advance);
        }
        return g->phase = Tracking;
    }
    if (n != 2 || a.id != g->a.id || b.id != g->b.id) goto reject;
    float x = (a.x - g->a.x) * g->direction;
    float y = (b.x - g->b.x) * g->direction;
    float vertical = fmaxf(fabsf(a.y-g->a.y), fabsf(b.y-g->b.y));
    if (vertical > .10f || (vertical > .018f && vertical > (x+y)*.5f)
        || x < -.015f || y < -.015f || fabsf(x-y) > .08f) goto reject;
    if (x >= .025f && y >= .025f && x+y >= .10f && vertical <= .7f*(x+y)*.5f) return g->phase = Matched;
    return Tracking;
reject:
    return g->phase = Rejected;
}

// A new touch can interrupt momentum before its own scroll begins.
typedef struct { bool direct, momentum; } Filter;
static inline bool consume(Filter *f, bool began, bool ended, bool inertia, bool last) {
    if (inertia) {
        bool drop = f->momentum;
        if (last) f->momentum = false;
        return drop;
    }
    if (began) f->momentum = f->direct;
    bool drop = f->direct;
    if (ended) f->direct = false;
    return drop;
}
