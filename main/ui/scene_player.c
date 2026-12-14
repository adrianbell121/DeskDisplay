/* Portable scene decoder. The browser compiler emits this bounded FLS2 format. */
#include "scene_player.h"
#include <stdio.h>
#include <string.h>
#include "scene_font.h"
#include "island_face.h"
#include "weather_layer.h"
#include "weather.h"
#include "minute_birds.h"
#include "cellular_automata.h"
#include "boids_face.h"
#include "fun_faces.h"
#include "esp_heap_caps.h"
#include <stdlib.h>

typedef struct {
    uint8_t type, w, h, frames, fps, format;
    int8_t x, y;
    uint16_t color, secondary, colors, flags;
    const uint8_t *palette, *pixels;
} layer_t;
static layer_t layers[32];
static unsigned count;
static uint16_t background;
static bool ready;
static int64_t started;
static uint16_t *island_pixels;
static cellular_automata_t *automata[32];
static boids_face_t *boids[32];
static uint16_t native[54 * 14];
static uint8_t opaque[54 * 14];
static unsigned native_w, native_h;

static uint16_t u16(const uint8_t *p) { return p[0] | ((uint16_t)p[1] << 8); }
static bool decode(const uint8_t *data, size_t size, bool install)
{
    if (!data || size < 8 || size > SCENE_MAX_BYTES || memcmp(data, "FLS2", 4)) return false;
    unsigned n = u16(data + 4);
    if (n > 32) return false;
    size_t offset = 8;
    for (unsigned i = 0; i < n; i++) {
        if (size - offset < 16) return false;
        const uint8_t *p = data + offset;
        layer_t layer = {.type=p[0], .x=(int8_t)p[1], .y=(int8_t)p[2], .w=p[3], .h=p[4],
            .frames=p[5], .fps=p[6], .format=p[7], .color=u16(p+8), .secondary=u16(p+10), .colors=u16(p+12), .flags=u16(p+14)};
        if (layer.type > 33 || layer.x < -63 || layer.y < -63 || !layer.w || layer.w > 64 ||
            !layer.h || layer.h > 64 || !layer.frames || layer.frames > 32 || !layer.fps ||
            layer.fps > 30 || layer.colors > 255 || (layer.format != 12 && layer.format != 24) || (layer.type==27?(layer.flags<9||layer.flags>450||(layer.flags-2)%7):layer.type>=22?layer.flags!=0:layer.type==17?(layer.flags!=WEATHER_PAYLOAD_BYTES&&layer.flags!=WEATHER_SKY_PAYLOAD_BYTES):layer.type>=18?layer.flags!=WEATHER_PAYLOAD_BYTES:layer.type>=5?layer.flags>15:layer.flags!=0)) return false;
        size_t length = (layer.type>=17 && layer.type<=21)||layer.type==27 ? layer.flags : layer.type ? 0 : (size_t)layer.w * layer.h * layer.frames;
        if (layer.type && (layer.frames != 1 || layer.colors)) return false;
        size_t bytes = layer.colors * 2 + length;
        offset += 16;
        if (bytes > size - offset) return false;
        layer.palette = data + offset;
        layer.pixels = layer.palette + layer.colors * 2;
        if(layer.type>=17&&layer.type<=21&&!weather_layer_valid(layer.pixels,layer.flags))return false;
        if(layer.type==27){const uint8_t *g=layer.pixels;if(g[0]!=1||!g[1]||g[1]>64||length!=2+7U*g[1])return false;for(unsigned j=0;j<g[1];j++){const uint8_t *c=g+2+j*7;if(c[0]<32||c[0]>126||c[1]<1||c[1]>8)return false;for(unsigned k=0;k<j;k++)if(g[2+k*7]==c[0])return false;for(int y=0;y<5;y++)if(c[2+y]>=(1U<<c[1]))return false;}}
        for (size_t k = 0; layer.type==0 && k < length; k++) if (layer.pixels[k] > layer.colors) return false;
        offset += bytes;
        if (install) layers[i] = layer;
    }
    if (offset != size) return false;
    if (install) { count=n; background=u16(data+6); }
    return true;
}
bool scene_player_validate(const uint8_t *data, size_t size) { return decode(data, size, false); }
void scene_player_reset_simulations(void)
{
    for(unsigned i=0;i<32;i++){free(automata[i]);automata[i]=NULL;boids_face_free(&boids[i]);}
}
bool scene_player_set(const uint8_t *data, size_t size, int64_t now_ms)
{
    if (!scene_player_validate(data,size)) return false;
    scene_player_reset_simulations();
    decode(data,size,true); started=now_ms; ready=true;
    bool configured=false;
    bool active=false;float lat=0,lon=0;
    for(unsigned i=0;i<count;i++)if(layers[i].type>=17&&layers[i].type<=21){const uint8_t *p=layers[i].pixels;if(!configured){memcpy(&lat,p+68,4);memcpy(&lon,p+72,4);configured=true;}active=active||(p[1]&&(p[0]==0||p[3]));}
    if(configured)board_weather_configure(lat,lon,active);
    if(!configured)board_weather_configure(0,0,false);
    return true;
}
bool scene_player_ready(void) { return ready; }
void scene_player_clear(void){ready=false;count=0;scene_player_reset_simulations();board_weather_configure(0,0,false);}
bool scene_player_set_live(const uint8_t *data,size_t size,int64_t now_ms)
{
    bool was_ready=ready;int64_t previous=started;
    bool ok=scene_player_set(data,size,now_ms);
    if(ok&&was_ready)started=previous;
    return ok;
}
static void dot(int x, int y, uint16_t color)
{
    if (x < 0 || y < 0 || x >= (int)native_w || y >= (int)native_h) return;
    unsigned i = y * native_w + x; native[i]=color; opaque[i]=1;
}
static void box(int x, int y, int w, int h, uint16_t color)
{ for (int j=0;j<h;j++) for (int i=0;i<w;i++) dot(x+i,y+j,color); }
static void text(const char *s, int x, int y, uint16_t color)
{
    for (; *s; s++,x+=4) {
        uint16_t bits=0;
        for (unsigned i=0;i<sizeof(scene_glyphs)/sizeof(scene_glyphs[0]);i++)
            if (scene_glyphs[i].ch==*s) { bits=scene_glyphs[i].bits; break; }
        for (int j=0;j<5;j++) for(int i=0;i<3;i++) if(bits & (1U<<(14-j*3-i))) dot(x+i,y+j,color);
    }
}
static void digit(int n, int x, int y, uint16_t color, bool blocks)
{
    if (blocks) {
        for(int j=0;j<7;j++)for(int i=0;i<5;i++)if(scene_digits[n][j]&(1U<<(4-i)))box(x+i*2,y+j*2,2,2,color);
        return;
    }
    unsigned s=scene_segments[n];
    if(s&1)box(x+1,y,5,2,color);
    if(s&2)box(x+5,y+1,2,5,color);
    if(s&4)box(x+5,y+7,2,5,color);
    if(s&8)box(x+1,y+11,5,2,color);
    if(s&16)box(x,y+7,2,5,color);
    if(s&32)box(x,y+1,2,5,color);
    if(s&64)box(x+1,y+6,5,2,color);
}
static void live(const layer_t *l, const struct tm *t, bool valid)
{
    native_w=l->type<=2?54:l->type==3?31:58;native_h=l->type<=2?14:l->type==3?5:1;
    memset(opaque,0,sizeof(opaque));
    if(!valid){if(l->type<=2)text("--:--",17,4,l->color);else if(l->type==3)text("-- --",6,0,l->color);return;}
    if(l->type<=2){
        int h=l->format==24?t->tm_hour:t->tm_hour%12?t->tm_hour%12:12;
        bool blocks=l->type==2;
        if(blocks){digit(h/10,0,0,l->color,true);digit(h%10,12,0,l->color,true);digit(t->tm_min/10,32,0,l->color,true);digit(t->tm_min%10,44,0,l->color,true);if(t->tm_sec%2==0){box(26,3,2,2,l->secondary);box(26,9,2,2,l->secondary);}}
        else{if(h>=10||l->format==24)digit(h/10,0,0,l->color,false);digit(h%10,9,0,l->color,false);digit(t->tm_min/10,22,0,l->color,false);digit(t->tm_min%10,31,0,l->color,false);dot(18,4,l->secondary);dot(18,9,l->secondary);if(l->format==12)text(t->tm_hour<12?"AM":"PM",42,6,l->secondary);}
    }else if(l->type==3){
        static const char *months[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};char s[12];
        snprintf(s,sizeof(s),"%s %d",months[t->tm_mon],t->tm_mday);text(s,((int)native_w-((int)strlen(s)*4-1))/2,0,l->color);
    }else{box(0,0,58,1,l->secondary);box(0,0,t->tm_sec*58/59,1,l->color);}
}
void scene_player_render(uint16_t *pixels, const struct tm *time, bool valid, int64_t now_ms, int64_t frame_wall_us)
{
    // Whole seconds and fraction come from the same frame snapshot. Sample the
    // debug override once too, so every bird shares exactly the same phase.
    const double bird_second=minute_bird_phase(time->tm_sec+(frame_wall_us%1000000)/1000000.0);
    for(unsigned i=0;i<4096;i++)pixels[i]=background;
    if(!ready)return;
    uint64_t elapsed=now_ms>started?(uint64_t)(now_ms-started):0;
    for(unsigned i=0;i<count;i++){
        const layer_t *l=&layers[i];unsigned frame=l->type?0:(elapsed*l->fps/1000)%l->frames;
        if(l->type==29){boids_face_render(&boids[i],pixels,l->x,l->y,l->w,l->h,(int64_t)elapsed);continue;}
        if(l->type>=30){fun_faces_render(l->type-30,pixels,l->x,l->y,l->w,l->h,(int64_t)elapsed);continue;}
        if(l->type==28){
            cellular_automata_render(&automata[i],pixels,l->x,l->y,l->w,l->h,l->color,time,valid,now_ms,frame_wall_us/1000);
            continue;
        }
        if(l->type==27){
            if(!valid)continue;
            if(!island_pixels)island_pixels=heap_caps_calloc(4096,sizeof(*island_pixels),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
            if(!island_pixels)continue;
            island_date_font_render(island_pixels,time,l->pixels);
            for(unsigned y=0;y<l->h;y++)for(unsigned x=0;x<l->w;x++){int tx=l->x+(int)x,ty=l->y+(int)y;unsigned sx=(2*x+1)*64/(2*l->w),sy=(2*y+1)*5/(2*l->h);if((unsigned)tx<64&&(unsigned)ty<64&&island_pixels[sy*64+sx])pixels[ty*64+tx]=l->color;}
            continue;
        }
        if(l->type>=22){
            if(!valid)continue;
            if(!island_pixels)island_pixels=heap_caps_calloc(4096,sizeof(*island_pixels),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
            if(!island_pixels)continue;
            minute_bird_render(island_pixels,l->type-22,bird_second,l->color);
            for(unsigned y=0;y<l->h;y++)for(unsigned x=0;x<l->w;x++){int tx=l->x+(int)x,ty=l->y+(int)y;unsigned sx=(2*x+1)*64/(2*l->w),sy=32+(2*y+1)*32/(2*l->h);uint16_t c=island_pixels[sy*64+sx];if((unsigned)tx<64&&(unsigned)ty<64&&c)pixels[ty*64+tx]=c;}
            continue;
        }
        if(l->type>=17){weather_layer_draw(pixels,l->pixels,l->type-17,l->x,l->y,l->w,l->h,l->color,l->secondary,elapsed/1000.0,valid?frame_wall_us/1000000.0:0);continue;}
        if(l->type>=5) {
            if(!island_pixels)island_pixels=heap_caps_calloc(4096,sizeof(*island_pixels),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
            if(!island_pixels)continue;
            unsigned part=l->type-5;
            const int *b=island_element_bounds[part];
            island_element_render(island_pixels,part,time,valid,now_ms*1000);
            for(unsigned y=0;y<l->h;y++)for(unsigned x=0;x<l->w;x++) {
                int tx=l->x+x,ty=l->y+y;
                if(tx<0||ty<0||tx>63||ty>63)continue;
                float u=(x+.5f)/l->w,v=(y+.5f)/l->h,old=u;
                unsigned rotation=(l->flags>>2)&3;
                if(rotation==1){u=v;v=1-old;}if(rotation==2){u=1-u;v=1-v;}if(rotation==3){u=1-v;v=old;}
                if(l->flags&1)u=1-u;
                if(l->flags&2)v=1-v;
                unsigned sx=b[0]+(unsigned)(u*b[2]),sy=b[1]+(unsigned)(v*b[3]);
                uint16_t color=island_pixels[sy*64+sx];
                static const uint16_t defaults[12][2]={{0xdf3b,0x8533},{0x8533,0x8533},{0x0105,0x0105},{0x0a0a,0x0906},{0x0aee,0x0968},{0x0bd1,0x09ea},{0xaccc,0x83a9},{0x440b,0x93a9},{0x440b,0x93a9},{0xe75b,0x9b68},{0x9dd6,0x9dd6},{0x9dd6,0x9dd6}};
                if(color==defaults[part][0])color=l->color;
                else if(color==defaults[part][1])color=l->secondary;
                if(island_pixels[sy*64+sx])pixels[ty*64+tx]=color;
            }
            continue;
        }
        if(l->type)live(l,time,valid);
        for(unsigned y=0;y<l->h;y++)for(unsigned x=0;x<l->w;x++){
            int tx=l->x+(int)x,ty=l->y+(int)y;if(tx<0||ty<0||tx>63||ty>63)continue;
            if(l->type){unsigned sx=(2*x+1)*native_w/(2*l->w),sy=(2*y+1)*native_h/(2*l->h),src=sy*native_w+sx;if(opaque[src])pixels[ty*64+tx]=native[src];}
            else{unsigned ix=l->pixels[(frame*l->h+y)*l->w+x];if(ix)pixels[ty*64+tx]=u16(l->palette+(ix-1)*2);}
        }
    }
}

unsigned scene_player_compare_island(const struct tm *time, bool valid, int64_t now_ms)
{
    uint16_t *expected=heap_caps_malloc(8192,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    uint16_t *actual=heap_caps_malloc(8192,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!expected||!actual){free(expected);free(actual);return UINT32_MAX;}
    island_face_render(expected,time,valid,now_ms*1000);
    scene_player_render(actual,time,valid,now_ms,0);
    unsigned differences=0;
    for(unsigned i=0;i<4096;i++)if(expected[i]!=actual[i])differences++;
    free(expected);free(actual);return differences;
}
