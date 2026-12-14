#include "fun_faces.h"
#include "fun_faces_settings.h"
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

#define TAU 6.283185307179586
typedef struct { float speed, cycle; uint32_t background, color, secondary, highlight; } palette_t;
#define PALETTE(name) {FF_##name##_SPEED, FF_##name##_CYCLE_SECONDS, FF_##name##_BACKGROUND, FF_##name##_COLOR, FF_##name##_SECONDARY, FF_##name##_HIGHLIGHT}

// The display task is the only caller, so all faces share one small scratch canvas.
static uint16_t canvas[4096];

static float hash(unsigned n)
{
    n ^= n >> 16; n *= 0x7feb352dU; n ^= n >> 15; n *= 0x846ca68bU; n ^= n >> 16;
    return (n & 65535) / 65535.0f;
}
static double fract(double n) { return n - floor(n); }
static float sine(double n) { return sinf((float)fmod(n, TAU)); }
static float cosine(double n) { return cosf((float)fmod(n, TAU)); }
static float clamp(float n) { return fmaxf(0, fminf(1, n)); }
static uint16_t rgb(uint32_t c) { return ((c >> 8) & 0xf800) | ((c >> 5) & 0x7e0) | ((c >> 3) & 31); }
static uint32_t mix(uint32_t a, uint32_t b, float f)
{
    f = clamp(f); uint32_t color = 0;
    for (unsigned shift = 0; shift <= 16; shift += 8) {
        unsigned channel = (unsigned)(((a >> shift) & 255) * (1 - f) + ((b >> shift) & 255) * f);
        color |= channel << shift;
    }
    return color;
}
static uint32_t color(const palette_t *p, double t, double index)
{
    return mix(p->color, p->secondary, .5f + .5f * sine(index * 1.7 + (p->cycle > 0 ? t * TAU / p->cycle : 0)));
}
static void dot(int x, int y, uint32_t c) { if ((unsigned)x < 64 && (unsigned)y < 64) canvas[y * 64 + x] = rgb(c); }
static void line(int x, int y, int tx, int ty, uint32_t c)
{
    int dx = abs(tx - x), sx = x < tx ? 1 : -1, dy = -abs(ty - y), sy = y < ty ? 1 : -1, error = dx + dy;
    for (;;) {
        dot(x, y, c); if (x == tx && y == ty) break;
        int twice = 2 * error;
        if (twice >= dy) { error += dy; x += sx; }
        if (twice <= dx) { error += dx; y += sy; }
    }
}

static void lava(const palette_t *p, double t)
{
    float bx[FF_LAVA_COUNT], by[FF_LAVA_COUNT], radius[FF_LAVA_COUNT];
    for (unsigned i = 0; i < FF_LAVA_COUNT; i++) {
        bx[i] = 32 + sine(t * (.28 + .08 * hash(i + 9)) + i * 2.4) * FF_LAVA_WOBBLE;
        by[i] = 32 + sine(t * (.36 + .14 * hash(i + 21)) + i * 2.1) * 26;
        radius[i] = FF_LAVA_SIZE * (.8f + .4f * hash(i + 31)); radius[i] *= radius[i];
    }
    uint32_t low = color(p, t, 0), high = color(p, t, 1.8f);
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        float field = 0;
        for (unsigned i = 0; i < FF_LAVA_COUNT; i++) { float dx = x - bx[i], dy = y - by[i]; field += radius[i] / (dx * dx + dy * dy + 1); }
        if (field < FF_LAVA_THRESHOLD * .5f) continue;
        uint32_t body = mix(low, high, y / 63.0f * .7f + clamp(field / FF_LAVA_THRESHOLD - 1) * .3f);
        if (field < FF_LAVA_THRESHOLD) body = mix(p->background, body, (field / FF_LAVA_THRESHOLD - .5f) * .55f);
        else if (field < FF_LAVA_THRESHOLD * 1.2f) body = mix(body, p->highlight, .18f);
        dot(x, y, body);
    }
}

static void warp(const palette_t *p, double t)
{
    double rotation = t * FF_WARP_TWIST;
    float cs = cosine(rotation), sn = sine(rotation);
    for (unsigned i = 0; i < FF_WARP_COUNT; i++) {
        float depth = (float)(1 - fract(hash(i + 101) + t * .24)), scale = FF_WARP_SPREAD / (.15f + depth);
        float ax = hash(i * 2 + 201) * 2 - 1, ay = hash(i * 2 + 202) * 2 - 1;
        float dx = ax * cs - ay * sn, dy = ax * sn + ay * cs;
        int x = (int)lroundf(32 + dx * scale), y = (int)lroundf(32 + dy * scale);
        if ((unsigned)x >= 64 || (unsigned)y >= 64) continue;
        float tail = FF_WARP_SPREAD / (.15f + depth + FF_WARP_TRAIL * .016f);
        uint32_t c = mix(p->background, color(p, t, i * .31f), .25f + .75f * (1 - depth));
        line((int)lroundf(32 + dx * tail), (int)lroundf(32 + dy * tail), x, y, c);
        if (depth < .32f) dot(x, y, mix(c, p->highlight, .65f));
    }
}

static void jellyfish(const palette_t *p, double t)
{
    for (unsigned i = 0; i < FF_JELLYFISH_BUBBLES; i++) {
        int x = (int)lroundf(hash(i + 301) * 63 + sine(t + i) * 1.5f), y = (int)(63 * (1 - fract(hash(i + 321) + t * (.025 + hash(i + 341) * .018))));
        uint32_t c = mix(p->background, p->secondary, .25f);
        dot(x - 1, y, c); dot(x + 1, y, c); dot(x, y - 1, c); dot(x, y + 1, c);
    }
    for (unsigned i = 0; i < FF_JELLYFISH_COUNT; i++) {
        float size = FF_JELLYFISH_SIZE * (.8f + hash(i + 401) * .4f);
        int cx = (int)lroundf(9 + (i + .5f) * 46 / FF_JELLYFISH_COUNT + sine(t * .7 + i * 2.2) * 4);
        int cy = (int)lroundf(21 + hash(i + 421) * 22 + sine(t * 1.4 + i * 2) * 4);
        uint32_t c = color(p, t, i * 1.3f);
        for (unsigned arm = 0; arm < FF_JELLYFISH_TENTACLES; arm++) {
            float start = cx - size * .65f + arm * size * 1.3f / (FF_JELLYFISH_TENTACLES - 1);
            for (unsigned d = 0; d <= FF_JELLYFISH_TENTACLE_LENGTH; d++) {
                float wave = sine(d * .45 - t * 3 + i + arm) * FF_JELLYFISH_SWAY * d / FF_JELLYFISH_TENTACLE_LENGTH;
                dot((int)lroundf(start + wave), cy + (int)d, mix(c, p->background, (float)d / FF_JELLYFISH_TENTACLE_LENGTH * .7f));
            }
        }
        for (int dy = -(int)ceilf(size); dy <= 0; dy++) for (int dx = -(int)ceilf(size); dx <= (int)ceilf(size); dx++) {
            if (dx * dx + dy * dy > size * size) continue;
            uint32_t body = mix(c, p->background, .1f + .35f * (dy + size) / size);
            if (dx < 0 && dy < -size * .45f) body = mix(body, p->highlight, .35f);
            dot(cx + dx, cy + dy, body);
        }
        bool blink = fract(t * .18 + i * .23) > .95;
        for (int eye = -1; eye <= 1; eye += 2) {
            dot(cx + eye * 2, cy - 2, blink ? FF_JELLYFISH_INK : p->highlight);
            if (!blink) dot(cx + eye * 2, cy - 1, FF_JELLYFISH_INK);
        }
        dot(cx, cy, FF_JELLYFISH_INK);
    }
}

static void fireworks(const palette_t *p, double t)
{
    for (unsigned i = 0; i < FF_FIREWORKS_COUNT; i++) {
        double cycle = t / FF_FIREWORKS_BURST_SECONDS + (double)i / FF_FIREWORKS_COUNT;
        float phase = (float)fract(cycle);
        unsigned seed = i * 97 + (unsigned)fmod(floor(cycle), 4294967296.0) * 13;
        float cx = 14 + hash(seed + 501) * 36, cy = 20 + hash(seed + 521) * 20;
        uint32_t c = color(p, t, seed * .2);
        if (phase < .22f) {
            float y = 63 - (63 - cy) * phase / .22f;
            for (unsigned tail = 0; tail <= FF_FIREWORKS_TRAIL + 1; tail++) dot((int)lroundf(cx), (int)lroundf(y + tail), mix(c, p->background, (float)tail / (FF_FIREWORKS_TRAIL + 2)));
            dot((int)lroundf(cx), (int)lroundf(y), p->highlight); continue;
        }
        float age = (phase - .22f) / .78f;
        for (unsigned j = 0; j < FF_FIREWORKS_PARTICLES; j++) {
            double angle = TAU * j / FF_FIREWORKS_PARTICLES + hash(seed + 541) * TAU;
            float reach = FF_FIREWORKS_SIZE * (.55f + .45f * hash(j + seed + 561));
            float vx = cosine(angle) * reach, vy = sine(angle) * reach;
            for (int tail = FF_FIREWORKS_TRAIL; tail >= 0; tail--) {
                float a = age - tail * .025f; if (a < 0) continue;
                float radius = a * (1.4f - .45f * a), fall = FF_FIREWORKS_GRAVITY * a * a;
                uint32_t spark = mix(p->background, c, (1 - age) * (1 - (float)tail / (FF_FIREWORKS_TRAIL + 1)));
                if (!tail && age < .15f) spark = mix(spark, p->highlight, .6f);
                dot((int)lroundf(cx + vx * radius), (int)lroundf(cy + vy * radius + fall), spark);
            }
        }
    }
}

void fun_faces_render(unsigned kind, uint16_t *pixels, int x, int y, unsigned w, unsigned h, int64_t now_ms)
{
    if (kind >= 4 || !pixels || !w || !h || w > 64 || h > 64) return;
    const palette_t palettes[] = {PALETTE(LAVA), PALETTE(WARP), PALETTE(JELLYFISH), PALETTE(FIREWORKS)};
    const palette_t *p = &palettes[kind];
    double t = (now_ms > 0 ? now_ms / 1000.0 : 0) * p->speed;
    for (unsigned i = 0; i < 4096; i++) canvas[i] = rgb(p->background);
    switch (kind) { case 0: lava(p, t); break; case 1: warp(p, t); break; case 2: jellyfish(p, t); break; default: fireworks(p, t); break; }
    for (unsigned dy = 0; dy < h; dy++) for (unsigned dx = 0; dx < w; dx++) {
        int tx = x + (int)dx, ty = y + (int)dy;
        if ((unsigned)tx < 64 && (unsigned)ty < 64) pixels[ty * 64 + tx] = canvas[((2 * dy + 1) * 64 / (2 * h)) * 64 + (2 * dx + 1) * 64 / (2 * w)];
    }
}
