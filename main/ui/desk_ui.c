#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include "board.h"
#include "island_face.h"
#include "scene_player.h"
#include "scene_store.h"
#include "cellular_automata.h"
#include "boids_face.h"
#include "fun_faces.h"
#include "reverse_clock.h"
#include "desk_ui.h"
#include "dashboard.h"
#include "network.h"
#include "diagnostics_face.h"
#include "esp_timer.h"
#include "lvgl.h"

enum { CLOCK, ISLAND, CUSTOM, AUTOMATA, DIAGNOSTICS, REVERSE, BOIDS, LAVA, WARP, JELLYFISH, FIREWORKS, FACE_COUNT, TEST = FACE_COUNT };
static const char *names[] = {"clock", "island", "custom", "automata", "diagnostics", "reverse", "boids", "lava", "warp", "jellyfish", "fireworks", "test"};
static int mode = ISLAND;
static cellular_automata_t *automata;
static reverse_clock_t *reverse_clock;
static boids_face_t *boids;
static int64_t test_until;
static uint16_t pixels[64 * 64] __attribute__((aligned(4)));
static lv_obj_t *canvas, *heading, *detail, *footer;
static time_t last_second = -1;
static desk_ui_state_t ui_state;
static uint16_t rgb(unsigned r, unsigned g, unsigned b)
{ return ((r & 248) << 8) | ((g & 252) << 3) | (b >> 3); }
static void pixel(int x, int y, uint16_t c)
{ if ((unsigned)x < 64 && (unsigned)y < 64) pixels[y * 64 + x] = c; }
static void rect(int x, int y, int w, int h, uint16_t c)
{ for (int dy = 0; dy < h; dy++) for (int dx = 0; dx < w; dx++) pixel(x + dx, y + dy, c); }
static const uint8_t digits[10][7] = {
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14},
};
static void digit(int value, int x, int y, uint16_t c)
{
    for (int row = 0; row < 7; row++) for (int col = 0; col < 5; col++)
        if (digits[value][row] & (1 << (4 - col))) rect(x + col * 2, y + row * 2, 2, 2, c);
}
static void clock_face(const struct tm *t, bool valid, float phase)
{
    const uint16_t white = rgb(216, 240, 255), cyan = rgb(52, 210, 218);
    if (valid) {
        int hour = t->tm_hour % 12;
        if (!hour) hour = 12;
        digit(hour / 10, 5, 17, white); digit(hour % 10, 17, 17, white);
        digit(t->tm_min / 10, 37, 17, white); digit(t->tm_min % 10, 49, 17, white);
        if (t->tm_sec % 2 == 0) { rect(31, 20, 2, 2, cyan); rect(31, 26, 2, 2, cyan); }
    } else {
        for (int x = 7; x < 60; x += 14) rect(x, 23, 8, 2, white);
    }
    for (int x = 0; x < 64; x++) {
        float wave = sinf(x * .085f + phase) * 3 + sinf(x * .14f - phase * .7f) * 2;
        int y = 51 + (int)wave;
        for (int d = 0; d < 5; d++) {
            unsigned strength = 160 / (d + 1);
            pixel(x, y + d, rgb(12, strength, strength + 48));
        }
    }
    rect(3, 62, 58, 1, rgb(8, 20, 28));
    if (valid) rect(3, 62, (t->tm_sec * 58) / 59, 1, cyan);
}
static void playful_clock(const struct tm *t, bool valid)
{
    rect(16, 2, 32, 11, rgb(4, 4, 12));
    if (!valid) { for (int x=18;x<45;x+=7) rect(x,7,4,1,0xffff); return; }
    unsigned hour=t->tm_hour%12?t->tm_hour%12:12;
    unsigned values[]={hour/10,hour%10,(unsigned)t->tm_min/10,(unsigned)t->tm_min%10};
    const int positions[]={18,24,34,40};
    for(unsigned n=0;n<4;n++)for(int y=0;y<7;y++)for(int x=0;x<5;x++)
        if(digits[values[n]][y]&(1U<<(4-x)))pixel(positions[n]+x,4+y,0xffff);
    pixel(31,6,0xffff);pixel(31,9,0xffff);
}
static lv_obj_t *label(int y, uint32_t color)
{
    lv_obj_t *obj = lv_label_create(lv_screen_active());
    lv_obj_set_style_text_font(obj, &lv_font_unscii_8, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(obj, 64);
    lv_obj_set_pos(obj, 0, y);
    lv_label_set_text(obj, "");
    return obj;
}
static void render(lv_timer_t *timer)
{
    (void)timer;
    int64_t now_us = esp_timer_get_time();
    if (mode == TEST && now_us > test_until) { mode = CLOCK; last_second = -1; }
    float phase = (now_us % 3600000000LL) / 1000000.0f;
    // Capture wall-clock seconds and microseconds together, before rendering.
    struct timeval frame_time;gettimeofday(&frame_time,NULL);
    time_t now = frame_time.tv_sec;
    struct tm t;
    localtime_r(&now, &t);
    bool valid = board_clock_valid();
    ui_state.minute = valid ? t.tm_min : -1;
    memset(pixels, 0, sizeof(pixels));
    if (mode == CLOCK) clock_face(&t, valid, phase);
    if (mode == ISLAND) island_face_render(pixels, &t, valid, now_us);
    if (mode == CUSTOM) scene_player_render(pixels, &t, valid, now_us / 1000,(int64_t)frame_time.tv_sec*1000000+frame_time.tv_usec);
    if (mode == AUTOMATA) cellular_automata_render(&automata,pixels,0,0,64,64,rgb(148,231,128),&t,valid,now_us/1000,(int64_t)frame_time.tv_sec*1000+frame_time.tv_usec/1000);
    if (mode == REVERSE) reverse_clock_render(&reverse_clock,pixels,valid,(int64_t)frame_time.tv_sec*1000+frame_time.tv_usec/1000);
    if (mode == BOIDS) boids_face_render(&boids,pixels,0,0,64,64,now_us/1000);
    if (mode >= LAVA && mode <= FIREWORKS) fun_faces_render((unsigned)(mode-LAVA),pixels,0,0,64,64,now_us/1000);
    if (mode >= BOIDS && mode <= FIREWORKS) playful_clock(&t,valid);
    if (mode == DIAGNOSTICS) {
        static char rows[8][32];
        if(now!=last_second){char ip[32]="OFFLINE",zip[6];
            if(!strcmp(board_network_status(),"connected"))dashboard_address(ip,sizeof(ip));
            dashboard_postal(zip);diagnostics_lines(rows,ip,zip,(uint64_t)(now_us/1000000),&t,valid);
        }
        diagnostics_render(pixels,rows);
    }
    if (mode == TEST) {
        static const uint16_t colors[] = {0xf800, 0x07e0, 0x001f, 0x8410};
        unsigned stage = (now_us / 1000000) % 4;
        rect(0, 0, 64, 64, colors[stage]);
        rect(0, 0, 3, 3, 0xffff); rect(61, 0, 3, 6, 0xffff);
        rect(0, 58, 3, 6, 0xffff); rect(58, 61, 6, 3, 0xffff);
    }
    lv_obj_invalidate(canvas);
    if (now == last_second) return;
    last_second = now;
    char top[16] = "SET TIME", date[16] = "USB SYNC";
    if (valid) {
        static const char *days[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
        static const char *months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
        snprintf(top, sizeof(top), "%s  %s", days[t.tm_wday], t.tm_hour < 12 ? "AM" : "PM");
        snprintf(date, sizeof(date), "%s %02d", months[t.tm_mon], t.tm_mday);
    }
    lv_label_set_text(heading, mode == CLOCK ? top : mode == TEST ? "RGB TEST" : "");
    lv_label_set_text(detail, mode == CLOCK ? date : "");
    lv_label_set_text(footer, "");
}
esp_err_t desk_ui_init(void)
{
    if (scene_player_ready()) mode = CUSTOM;
    lv_obj_t *screen = lv_screen_active();
    lv_obj_remove_style_all(screen);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    canvas = lv_canvas_create(screen);
    lv_canvas_set_buffer(canvas, pixels, 64, 64, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(canvas, 0, 0);
    heading = label(3, 0x4db0b8);
    detail = label(36, 0x9faec0);
    footer = label(55, 0xb8dae7);
    if (!lv_timer_create(render, 33, NULL)) return ESP_ERR_NO_MEM;
    render(NULL);
    return ESP_OK;
}
bool desk_ui_mode(const char *name)
{
    if(!strcmp(name,"next")){desk_ui_next();return true;}
    for (int i = CLOCK; i < FACE_COUNT; i++) if (strcmp(name, names[i]) == 0) {
        if (i == CUSTOM && !scene_player_ready()) return false;
        if (i == CUSTOM || mode == CUSTOM) scene_player_reset_simulations();
        boids_face_free(&boids);
        if (i == AUTOMATA) {free(automata);automata=NULL;}
        if (i == REVERSE) {free(reverse_clock);reverse_clock=NULL;}
        mode = i; last_second = -1; return true;
    }
    return false;
}
void desk_ui_next(void)
{
    if(scene_store_faces_next())return;
    desk_ui_mode(mode>=AUTOMATA&&mode<FIREWORKS?names[mode+1]:mode==FIREWORKS?(scene_player_ready()?"custom":"island"):"automata");
}
void desk_ui_custom_changed(void) { boids_face_free(&boids); mode = CUSTOM; last_second = -1; }
const char *desk_ui_mode_name(void) { return names[mode]; }
void desk_ui_test(void) { boids_face_free(&boids); scene_player_reset_simulations(); mode = TEST; test_until = esp_timer_get_time() + 8000000; last_second = -1; }
void desk_ui_get_state(desk_ui_state_t *state)
{
    *state = ui_state;
    state->birds = mode == ISLAND ? island_bird_state() : "inactive";
    state->birds_next_ms = mode == ISLAND ? island_bird_next_ms(esp_timer_get_time()) : -1;
}
