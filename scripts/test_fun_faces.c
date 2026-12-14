#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../main/ui/fun_faces.h"

int main(void)
{
    struct { uint16_t guard_a; uint16_t pixels[4096]; uint16_t guard_b; } frame = {0};
    uint16_t first[4096], previous[4096] = {0};
    frame.guard_a = 0xa55a; frame.guard_b = 0x5aa5;
    for (unsigned kind = 0; kind < 4; kind++) {
        fun_faces_render(kind, frame.pixels, 0, 0, 64, 64, 2000); memcpy(first, frame.pixels, sizeof(first));
        fun_faces_render(kind, frame.pixels, 0, 0, 64, 64, 2000); assert(!memcmp(first, frame.pixels, sizeof(first)));
        if (kind) assert(memcmp(first, previous, sizeof(first)));
        memcpy(previous, first, sizeof(first));
        fun_faces_render(kind, frame.pixels, 0, 0, 64, 64, 3000); assert(memcmp(first, frame.pixels, sizeof(first)));
        memset(frame.pixels, 0, sizeof(frame.pixels));
        fun_faces_render(kind, frame.pixels, -31, 60, 32, 32, 86400000);
        for (unsigned y = 0; y < 64; y++) for (unsigned x = 0; x < 64; x++) if (x || y < 60) assert(!frame.pixels[y * 64 + x]);
        assert(frame.guard_a == 0xa55a && frame.guard_b == 0x5aa5);
        fun_faces_render(kind, frame.pixels, 0, 0, 1, 1, -1);
    }
    memcpy(first, frame.pixels, sizeof(first));
    fun_faces_render(4, frame.pixels, 0, 0, 64, 64, 0); assert(!memcmp(first, frame.pixels, sizeof(first)));
    fun_faces_render(0, frame.pixels, 0, 0, 0, 64, 0); assert(!memcmp(first, frame.pixels, sizeof(first)));
    fun_faces_render(0, NULL, 0, 0, 64, 64, 0);
    puts("Whimsical face rendering checks passed");
    return 0;
}
