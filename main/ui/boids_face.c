#include "boids_face.h"
#include "boids_settings.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

typedef struct { float x, y, vx, vy, trail[17][2]; } boid_t;
struct boids_face {
    boid_t birds[96];
    uint16_t image[4096];
    unsigned head;
    int64_t updated_ms;
    double seconds;
};
static float wrap(float n) { return n - floorf(n / 64) * 64; }
static float delta(float n) { return n - floorf((n + 32) / 64) * 64; }
static float random_unit(uint32_t *seed)
{ *seed = *seed * 1664525U + 1013904223U; return (*seed >> 8) / 16777216.0f; }
static void limit(float *x, float *y, float maximum)
{
    float length = sqrtf(*x * *x + *y * *y);
    if (length > maximum && length > 0) { *x *= maximum / length; *y *= maximum / length; }
}
static void initialize(boids_face_t *s, int64_t now_ms)
{
    memset(s, 0, sizeof(*s)); s->updated_ms = now_ms;
    uint32_t seed = BOIDS_SEED;
    for (unsigned i = 0; i < BOIDS_COUNT; i++) {
        boid_t *b = &s->birds[i]; b->x = random_unit(&seed) * 64; b->y = random_unit(&seed) * 64;
        float angle = random_unit(&seed) * 6.283185307f, speed = (BOIDS_MIN_SPEED + BOIDS_MAX_SPEED) * .5f;
        b->vx = cosf(angle) * speed; b->vy = sinf(angle) * speed;
        for (unsigned j = 0; j <= BOIDS_TRAIL_LENGTH; j++) { b->trail[j][0] = b->x; b->trail[j][1] = b->y; }
    }
}
static void step(boids_face_t *s)
{
    float next[96][2], dt = BOIDS_UPDATE_MS / 1000.0f;
    float angle = (float)fmod(s->seconds / BOIDS_ATTRACTOR_PERIOD_SECONDS, 1.0) * 6.283185307f;
    float tx = 32 + cosf(angle) * BOIDS_ATTRACTOR_RADIUS, ty = 32 + sinf(angle) * BOIDS_ATTRACTOR_RADIUS;
    for (unsigned i = 0; i < BOIDS_COUNT; i++) {
        const boid_t *b = &s->birds[i]; float sx = 0, sy = 0, ax = 0, ay = 0, cx = 0, cy = 0; unsigned neighbors = 0;
        for (unsigned j = 0; j < BOIDS_COUNT; j++) if (i != j) {
            const boid_t *other = &s->birds[j]; float dx = delta(other->x - b->x), dy = delta(other->y - b->y), d2 = dx * dx + dy * dy;
            if (d2 < BOIDS_NEIGHBOR_RADIUS * BOIDS_NEIGHBOR_RADIUS) {
                neighbors++; ax += other->vx; ay += other->vy; cx += dx; cy += dy;
                if (d2 < BOIDS_SEPARATION_RADIUS * BOIDS_SEPARATION_RADIUS) {
                    // Coincident birds still separate deterministically instead of dividing by zero.
                    if (d2 < .0001f) { sx += i < j ? -1 : 1; sy += i < j ? 1 : -1; }
                    else { sx -= dx / d2; sy -= dy / d2; }
                }
            }
        }
        float dx = delta(tx - b->x), dy = delta(ty - b->y), distance = sqrtf(dx * dx + dy * dy);
        if (distance > 0) { dx /= distance; dy /= distance; }
        float fx = sx * BOIDS_SEPARATION_WEIGHT * BOIDS_MAX_SPEED, fy = sy * BOIDS_SEPARATION_WEIGHT * BOIDS_MAX_SPEED;
        if (neighbors) {
            fx += (ax / neighbors - b->vx) * BOIDS_ALIGNMENT_WEIGHT + cx / neighbors * BOIDS_COHESION_WEIGHT;
            fy += (ay / neighbors - b->vy) * BOIDS_ALIGNMENT_WEIGHT + cy / neighbors * BOIDS_COHESION_WEIGHT;
        }
        fx += (dx * BOIDS_ATTRACTOR_WEIGHT - dy * BOIDS_SWIRL_WEIGHT) * BOIDS_MAX_SPEED;
        fy += (dy * BOIDS_ATTRACTOR_WEIGHT + dx * BOIDS_SWIRL_WEIGHT) * BOIDS_MAX_SPEED;
        limit(&fx, &fy, BOIDS_MAX_FORCE);
        float vx = b->vx + fx * dt, vy = b->vy + fy * dt, speed = sqrtf(vx * vx + vy * vy);
        if (speed < BOIDS_MIN_SPEED) {
            if (speed > .00001f) { vx *= BOIDS_MIN_SPEED / speed; vy *= BOIDS_MIN_SPEED / speed; }
            else { vx = BOIDS_MIN_SPEED; vy = 0; }
        }
        limit(&vx, &vy, BOIDS_MAX_SPEED); next[i][0] = vx; next[i][1] = vy;
    }
    s->head = (s->head + 1) % (BOIDS_TRAIL_LENGTH + 1);
    for (unsigned i = 0; i < BOIDS_COUNT; i++) {
        boid_t *b = &s->birds[i]; b->vx = next[i][0]; b->vy = next[i][1];
        b->x = wrap(b->x + b->vx * dt); b->y = wrap(b->y + b->vy * dt);
        b->trail[s->head][0] = b->x; b->trail[s->head][1] = b->y;
    }
    s->seconds += dt;
}
static uint16_t rgb(float r, float g, float b)
{ return (uint16_t)((((unsigned)r & 248) << 8) | (((unsigned)g & 252) << 3) | ((unsigned)b >> 3)); }
static uint16_t color(unsigned i, double seconds, float light)
{
    float phase = (float)i / BOIDS_COUNT;
    if (BOIDS_COLOR_CYCLE_SECONDS > 0) phase += (float)fmod(seconds / (BOIDS_COLOR_CYCLE_SECONDS > 0 ? BOIDS_COLOR_CYCLE_SECONDS : 1), 1.0);
    phase -= floorf(phase); light *= BOIDS_BRIGHTNESS;
    float channels[3];
    if (BOIDS_COLOR_MODE == 2) {
        for (unsigned c = 0; c < 3; c++) { float n = fabsf(fmodf(phase * 6 + (c == 0 ? 0 : c == 1 ? 4 : 2), 6) - 3) - 1; channels[c] = fminf(1, fmaxf(0, n)) * 255 * light; }
    } else {
        float blend = BOIDS_COLOR_MODE == 1 ? .5f - .5f * cosf(phase * 6.283185307f) : 0;
        for (unsigned c = 0; c < 3; c++) { unsigned shift = 16 - c * 8; float a = (float)((BOIDS_COLOR >> shift) & 255), b = (float)((BOIDS_SECONDARY_COLOR >> shift) & 255); channels[c] = (a + (b - a) * blend) * light; }
    }
    return rgb(channels[0], channels[1], channels[2]);
}
static void dot(boids_face_t *s, float x, float y, uint16_t c)
{ s->image[(unsigned)wrap(floorf(y + .5f)) * 64 + (unsigned)wrap(floorf(x + .5f))] = c; }
static void draw(boids_face_t *s)
{
    uint16_t background = rgb((BOIDS_BACKGROUND_COLOR >> 16) & 255, (BOIDS_BACKGROUND_COLOR >> 8) & 255, BOIDS_BACKGROUND_COLOR & 255);
    for (unsigned i = 0; i < 4096; i++) s->image[i] = background;
    for (int age = BOIDS_TRAIL_LENGTH; age >= 0; age--) for (unsigned i = 0; i < BOIDS_COUNT; i++) {
        boid_t *b = &s->birds[i]; unsigned at = (s->head + BOIDS_TRAIL_LENGTH + 1 - age) % (BOIDS_TRAIL_LENGTH + 1);
        float light = powf(BOIDS_TRAIL_DECAY, (float)age); if (light <= 0) continue;
        dot(s, b->trail[at][0], b->trail[at][1], color(i, s->seconds, light));
    }
    for (unsigned i = 0; i < BOIDS_COUNT; i++) {
        boid_t *b = &s->birds[i]; float speed = sqrtf(b->vx * b->vx + b->vy * b->vy);
        float dx = speed > .00001f ? b->vx / speed : 1, dy = speed > .00001f ? b->vy / speed : 0;
        uint16_t c = color(i, s->seconds, .7f);
        for (unsigned wing = 1; wing <= BOIDS_WING_SPAN; wing++) {
            dot(s, b->x - dx * wing + dy * wing, b->y - dy * wing - dx * wing, c);
            dot(s, b->x - dx * wing - dy * wing, b->y - dy * wing + dx * wing, c);
        }
        dot(s, b->x, b->y, color(i, s->seconds, 1));
    }
}
void boids_face_render(boids_face_t **state, uint16_t *pixels, int x, int y, unsigned w, unsigned h, int64_t now_ms)
{
    if (!state || !pixels || !w || !h || w > 64 || h > 64) return;
    if (!*state) {
#ifdef ESP_PLATFORM
        *state = heap_caps_malloc(sizeof(**state), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
        *state = malloc(sizeof(**state));
#endif
        if (!*state) return;
        initialize(*state, now_ms);
    }
    boids_face_t *s = *state;
    if (now_ms < s->updated_ms) initialize(s, now_ms);
    int64_t elapsed = now_ms - s->updated_ms;
    if (elapsed > BOIDS_UPDATE_MS * 8) { s->updated_ms = now_ms - BOIDS_UPDATE_MS * 8; elapsed = BOIDS_UPDATE_MS * 8; }
    while (elapsed >= BOIDS_UPDATE_MS) { step(s); s->updated_ms += BOIDS_UPDATE_MS; elapsed -= BOIDS_UPDATE_MS; }
    draw(s);
    for (unsigned py = 0; py < h; py++) for (unsigned px = 0; px < w; px++) {
        int tx = x + (int)px, ty = y + (int)py; if ((unsigned)tx >= 64 || (unsigned)ty >= 64) continue;
        pixels[ty * 64 + tx] = s->image[((2 * py + 1) * 64 / (2 * h)) * 64 + (2 * px + 1) * 64 / (2 * w)];
    }
}
void boids_face_free(boids_face_t **state) { if (state) { free(*state); *state = NULL; } }
