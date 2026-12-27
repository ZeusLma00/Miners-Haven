// The Star Shard's model: see shard3d.h. A four-pointed star cut like a gem: an outline of tips and
// notches, a raised ring halfway in and a point in the middle, the same on the back. Every facet is flat
// shaded, and one that catches the light flashes, so it sparkles as it turns.
#include "shard3d.h"
#include <math.h>

// the outline, clockwise from the top: tip, notch, tip, notch...
static const float OUT[8][2] = { { 0, 1.0f }, { 0.215f, 0.25f }, { 0.74f, 0 }, { 0.215f, -0.27f }, { 0, -SHARD_LOW }, { -0.215f, -0.27f }, { -0.74f, 0 }, { -0.215f, 0.25f } };
#define RING   0.54f            // the raised ring: this far out...
#define RING_Z 0.22f            // ...and this far forward
#define HEART_Z 0.42f

static const float HEART[3] = { 1.20f, 1.00f, 0.50f };        // (always bright)
static const float RING_TIP[3] = { 0.70f, 0.40f, 1.00f }, RING_NOTCH[3] = { 1.00f, 0.62f, 0.62f };
static const float EDGE_TIP[3] = { 0.94f, 0.76f, 1.00f }, EDGE_NOTCH[3] = { 0.42f, 0.20f, 0.86f };

static const float SHADOW[3] = { 0.40f, 0.16f, 0.72f };                       // facets turned from the light go violet, not brown

typedef struct { const Shard3d* s; ShardEmit emit; float cs, sn, tc, ts; } Cut;

static void turn(const Cut* k, const float in[3], float out[3]) {            // a slight lean, then the yaw
    float x = in[0] * k->tc - in[1] * k->ts, y = in[0] * k->ts + in[1] * k->tc;
    out[0] = x * k->cs + in[2] * k->sn; out[1] = y; out[2] = -x * k->sn + in[2] * k->cs;
}
// One flat facet: corners in the model's own space (from at), their colors
static void facet(const Cut* k, const float at[3], const float v[4][3], const float* const col[4]) {
    const Shard3d* s = k->s;
    float p[4][3], c[4][3], q[4][3], n[3];
    for (int i = 0; i < 4; i++) turn(k, v[i], q[i]);
    float a[3], b[3];
    for (int i = 0; i < 3; i++) { a[i] = q[2][i] - q[0][i]; b[i] = q[3][i] - q[1][i]; }           // (the diagonals: right for triangles too)
    n[0] = a[1] * b[2] - a[2] * b[1]; n[1] = a[2] * b[0] - a[0] * b[2]; n[2] = a[0] * b[1] - a[1] * b[0];
    float mid = 0, l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (l < 1e-9f) return;
    for (int i = 0; i < 3; i++) mid += n[i] * (q[0][i] + q[1][i] + q[2][i] + q[3][i]);
    if (mid < 0) l = -l;                                                     // always outward
    float see = 0, el = 0, e[3];
    for (int i = 0; i < 3; i++) {
        n[i] /= l;
        for (int j = 0; j < 4; j++) p[j][i] = (&s->x)[i] + at[i] + q[j][i] * s->size;
        e[i] = s->eye[i] - p[0][i];
        see += n[i] * e[i]; el += e[i] * e[i];
    }
    if (see <= 0) return;
    // the light: from high on the viewer's left, so a facet flashes when it comes round
    el = 1.0f / sqrtf(el + 1e-6f);
    float ex = e[0] * el, ez = e[2] * el, hx = ex * 0.62f - ez * 0.42f, hy = 0.62f, hz = ez * 0.62f + ex * 0.42f;
    float d = n[0] * hx + n[1] * hy + n[2] * hz;
    float shade = 0.50f + 0.68f * (d > 0 ? d : 0), flash = d > 0.86f ? (d - 0.86f) * 4.5f : 0;
    for (int j = 0; j < 4; j++) for (int i = 0; i < 3; i++)
        c[j][i] = ((col[j] == HEART ? HEART[i] : col[j][i] * shade + SHADOW[i] * (1 - shade)) + flash) * (s->light[i] * (1 - s->glow) + s->glow);
    k->emit(p, c);
}

void shard3dDraw(const Shard3d* s, ShardEmit emit) {
    // it turns, but lingers while its star faces you and hurries past its narrow sides
    float yaw = atan2f(s->eye[0] - s->x, s->eye[2] - s->z) + s->yaw - 0.36f * sinf(2 * s->yaw);
    Cut k = { s, emit, cosf(yaw), sinf(yaw), cosf(0.16f), sinf(0.16f) };
    static const float MIDDLE[3] = { 0, 0, 0 };
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) & 7;
            float z = side * RING_Z, h[3] = { 0, 0, side * HEART_Z };
            float ri[3] = { OUT[i][0] * RING, OUT[i][1] * RING, z }, rj[3] = { OUT[j][0] * RING, OUT[j][1] * RING, z };
            const float* ci = i & 1 ? RING_NOTCH : RING_TIP, *cj = j & 1 ? RING_NOTCH : RING_TIP;
            float in[4][3] = { { 0, 0, h[2] }, { ri[0], ri[1], z }, { rj[0], rj[1], z }, { rj[0], rj[1], z } };
            float out[4][3] = { { ri[0], ri[1], z }, { OUT[i][0], OUT[i][1], 0 }, { OUT[j][0], OUT[j][1], 0 }, { rj[0], rj[1], z } };
            const float* const cin[4] = { HEART, ci, cj, cj };
            const float* const cout[4] = { ci, i & 1 ? EDGE_NOTCH : EDGE_TIP, j & 1 ? EDGE_NOTCH : EDGE_TIP, cj };
            facet(&k, MIDDLE, in, cin);
            facet(&k, MIDDLE, out, cout);
        }
    for (int c = 0; c < s->chips; c++) {                                     // the chips: slivers, each with its own spin
        float a = s->time * 0.021f + c * 6.2832f / s->chips, r = (0.92f + 0.10f * (c & 1)) * s->size;
        float at[3] = { cosf(a) * r, (0.42f * sinf(s->time * 0.034f + c * 2.2f) + (c & 1 ? 0.30f : -0.34f)) * s->size, sinf(a) * r };
        float w = 0.075f + 0.02f * (c & 1), h = 0.20f + 0.05f * ((c + 1) & 1), y = s->time * 0.05f + c;
        Cut kc = { s, emit, cosf(y), sinf(y), cosf(0.5f - c * 0.35f), sinf(0.5f - c * 0.35f) };
        for (int i = 0; i < 4; i++) {
            float x0 = i == 0 ? w : i == 2 ? -w : 0, z0 = i == 1 ? w : i == 3 ? -w : 0, x1 = i == 3 ? w : i == 1 ? -w : 0, z1 = i == 0 ? w : i == 2 ? -w : 0;
            float v[4][3] = { { 0, h, 0 }, { x0, 0, z0 }, { 0, -h, 0 }, { x1, 0, z1 } };
            static const float* const cc[4] = { EDGE_TIP, RING_NOTCH, RING_TIP, RING_NOTCH };
            facet(&kc, at, v, cc);
        }
    }
}
