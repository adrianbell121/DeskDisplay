#pragma once
#include <stdint.h>

// kind: 0 Lava Lounge, 1 Warp Drive, 2 Jellyfish Disco, 3 Firework Party.
void fun_faces_render(unsigned kind, uint16_t *pixels, int x, int y,
                      unsigned w, unsigned h, int64_t now_ms);
