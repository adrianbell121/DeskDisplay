/* Generate boids_settings.h first; compile with its directory on the include path. */
#include <assert.h>
#include <stdio.h>
#include "../main/ui/boids_face.c"

int main(void)
{
    boids_face_t *s = NULL; uint16_t pixels[4098] = {0}; pixels[0] = 123; pixels[4097] = 456;
    assert(delta(-62) == 2 && delta(62) == -2);
    boids_face_render(&s, pixels + 1, 0, 0, 64, 64, 0); assert(s);
    boids_face_t *other = malloc(sizeof(*other)); assert(other); initialize(other, 0);
    for (unsigned n = 0; n < 1000; n++) {
        step(s); step(other);
        for (unsigned i = 0; i < BOIDS_COUNT; i++) {
            boid_t *b = &s->birds[i]; float speed = sqrtf(b->vx * b->vx + b->vy * b->vy);
            assert(isfinite(b->x) && isfinite(b->y) && b->x >= 0 && b->x < 64 && b->y >= 0 && b->y < 64);
            assert(speed >= BOIDS_MIN_SPEED - .0001f && speed <= BOIDS_MAX_SPEED + .0001f);
        }
    }
    assert(!memcmp(s->birds, other->birds, sizeof(s->birds))); free(other);
    if (BOIDS_SEPARATION_WEIGHT == 0 && BOIDS_ALIGNMENT_WEIGHT == 0 && BOIDS_COHESION_WEIGHT == 0 && BOIDS_ATTRACTOR_WEIGHT == 0 && BOIDS_SWIRL_WEIGHT == 0) {
        initialize(s, 0); float vx = s->birds[0].vx, vy = s->birds[0].vy;
        for (unsigned n = 0; n < 100; n++) step(s);
        assert(fabsf(s->birds[0].vx - vx) < .00001f && fabsf(s->birds[0].vy - vy) < .00001f);
    }
    initialize(s, 0); boids_face_render(&s, pixels + 1, -3, 5, 64, 64, 3600000);
    assert(s->seconds <= BOIDS_UPDATE_MS * 8 / 1000.0 + .000001);
    boids_face_render(&s, pixels + 1, 0, 0, 64, 64, 0); assert(s->seconds == 0);
    assert(pixels[0] == 123 && pixels[4097] == 456);
    boids_face_free(&s); assert(!s); boids_face_free(&s);
    printf("Boids motion, determinism, speed, wrap, clipping and catchup checks passed (%u birds, %zu state bytes)\n", BOIDS_COUNT, sizeof(boids_face_t));
    return 0;
}
