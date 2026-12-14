#pragma once
#include <stdint.h>

typedef struct boids_face boids_face_t;
void boids_face_render(boids_face_t **state, uint16_t *pixels, int x, int y,
                       unsigned w, unsigned h, int64_t now_ms);
void boids_face_free(boids_face_t **state);
