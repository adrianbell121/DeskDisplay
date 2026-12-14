#include "animation_config.h"
#include "cJSON.h"
#include "nvs.h"
#include "esp_random.h"
#include "esp_lvgl_port.h"
#include "desk_ui.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
typedef struct {const char *group,*section,*key,*kind;size_t offset;double min,max;const char *choices,*fallback;} field_t;
#define ANIMATION_CONFIG_IMPLEMENTATION
#include "animation_settings.h"
animation_values_t animation_values;
static unsigned revision;
static cJSON *saved;
#define CONFIG_MAX_BYTES 16384
void animation_config_defaults(void){animation_values=defaults;}
unsigned animation_config_revision(void){return revision;}

static cJSON *container(cJSON *root,const field_t *f){cJSON *g=cJSON_GetObjectItemCaseSensitive(root,f->group);return f->section[0]?cJSON_GetObjectItemCaseSensitive(g,f->section):g;}
static bool simulation_settings_changed(cJSON *config){
 for(unsigned i=0;i<sizeof(fields)/sizeof(*fields);i++){
  const field_t *f=&fields[i];
  if(!strncmp(f->key,"time_border_",sizeof("time_border_")-1))continue;
  if(!cJSON_Compare(cJSON_GetObjectItemCaseSensitive(container(saved,f),f->key),
                   cJSON_GetObjectItemCaseSensitive(container(config,f),f->key),true))return true;
 }
 return false;
}
static bool decode(cJSON *config,animation_values_t *out){
 *out=defaults;
 cJSON_DeleteItemFromObjectCaseSensitive(cJSON_GetObjectItemCaseSensitive(config,"cellular"),"time_border_color");
 for(unsigned i=0;i<sizeof(fields)/sizeof(*fields);i++){
  const field_t *f=&fields[i];
  cJSON *group=container(config,f),*v=cJSON_GetObjectItemCaseSensitive(group,f->key);
  unsigned char *p=(unsigned char *)out+f->offset;
  if(!v&&f->fallback){
   v=cJSON_Parse(f->fallback);
   if(!v||!cJSON_AddItemToObject(group,f->key,v)){cJSON_Delete(v);return false;}
  }
  if(!strcmp(f->kind,"pixels")){
   if(!cJSON_IsString(v))return false;
   size_t n=strlen(v->valuestring);
   if(n&&(n!=(size_t)f->max||strspn(v->valuestring,"012")!=n))return false;
   *(const char **)p=v->valuestring;
  }else if(!strcmp(f->kind,"color")){
   if(!cJSON_IsString(v)||strlen(v->valuestring)!=7||v->valuestring[0]!='#'||strspn(v->valuestring+1,"0123456789abcdefABCDEF")!=6)return false;
   *(uint32_t *)p=strtoul(v->valuestring+1,NULL,16);
  }else if(!strcmp(f->kind,"enum")){
   if(!cJSON_IsString(v))return false;
   const char *at=f->choices;unsigned index=0;bool found=false;
   while(*at){const char *end=strchr(at,'|');size_t n=end?(size_t)(end-at):strlen(at);if(strlen(v->valuestring)==n&&!strncmp(at,v->valuestring,n)){found=true;break;}if(!end)break;at=end+1;index++;}
   if(!found)return false;
   *(uint32_t *)p=index;
  }else{
   if(!cJSON_IsNumber(v)||!isfinite(v->valuedouble)||v->valuedouble<f->min||v->valuedouble>f->max)return false;
   if(!strcmp(f->kind,"integer")){if(floor(v->valuedouble)!=v->valuedouble)return false;*(uint32_t *)p=(uint32_t)v->valuedouble;}else *(float *)p=(float)v->valuedouble;
  }
 }
 return out->ca_time_reverse_frames*(uint64_t)out->ca_update_ms+out->ca_time_hold_seconds*1000<=60000&&
        60%out->ca_clear_every_minutes==0&&
        out->ca_time_border_inner_gap+out->ca_time_border_width+out->ca_time_border_outer_gap<=7&&
        out->boids_min_speed<=out->boids_max_speed&&out->boids_separation_radius<=out->boids_neighbor_radius;
}
char *animation_config_json(void){
 cJSON *root=cJSON_CreateObject();cJSON_AddNumberToObject(root,"revision",revision);cJSON_AddItemToObject(root,"config",cJSON_Duplicate(saved,true));cJSON_AddItemToObject(root,"fields",cJSON_Parse(schema_json));char *text=cJSON_PrintUnformatted(root);cJSON_Delete(root);return text;
}
void animation_config_init(void){
 animation_values=defaults;revision=esp_random();
 saved=cJSON_Parse(default_json);
 nvs_handle_t handle;
 if(nvs_open("animation",NVS_READONLY,&handle)!=ESP_OK)return;
 size_t n=0;
 esp_err_t err=nvs_get_blob(handle,"config",NULL,&n);
 bool legacy=err==ESP_ERR_NVS_NOT_FOUND||err==ESP_ERR_NVS_TYPE_MISMATCH;
 if(legacy)err=nvs_get_str(handle,"config",NULL,&n);
 char *text=err==ESP_OK&&n>0&&n<=CONFIG_MAX_BYTES?malloc(n):NULL;
 if(text){
  err=legacy?nvs_get_str(handle,"config",text,&n):nvs_get_blob(handle,"config",text,&n);
  if(err==ESP_OK){
   cJSON *candidate=cJSON_ParseWithLengthOpts(text,n,NULL,true);
   animation_values_t values;
   if(decode(candidate,&values)){cJSON_Delete(saved);saved=candidate;animation_values=values;}
   else cJSON_Delete(candidate);
  }
  free(text);
 }
 nvs_close(handle);
}
esp_err_t animation_config_save(const char *json){
 cJSON *root=cJSON_Parse(json),*config=cJSON_GetObjectItemCaseSensitive(root,"config"),*rev=cJSON_GetObjectItemCaseSensitive(root,"revision");animation_values_t values;
 if(!decode(config,&values)||!cJSON_IsNumber(rev)){cJSON_Delete(root);return ESP_ERR_INVALID_ARG;}
 if(rev->valuedouble!=revision){cJSON_Delete(root);return ESP_ERR_INVALID_STATE;}
 char *text=cJSON_PrintUnformatted(config);if(!text){cJSON_Delete(root);return ESP_ERR_NO_MEM;}
 size_t n=strlen(text)+1;
 if(n>CONFIG_MAX_BYTES){free(text);cJSON_Delete(root);return ESP_ERR_INVALID_ARG;}
 if(!lvgl_port_lock(2000)){free(text);cJSON_Delete(root);return ESP_ERR_TIMEOUT;}
 nvs_handle_t handle;esp_err_t err=nvs_open("animation",NVS_READWRITE,&handle);
 // A painted border and settings can exceed the NVS string limit.
 if(err==ESP_OK){err=nvs_set_blob(handle,"config",text,n);if(err==ESP_OK)err=nvs_commit(handle);nvs_close(handle);}
 if(err==ESP_OK){
  bool reset=simulation_settings_changed(config);
  animation_values=values;cJSON_Delete(saved);saved=cJSON_DetachItemFromObjectCaseSensitive(root,"config");revision++;
  if(reset)desk_ui_mode(desk_ui_mode_name());
 }
 lvgl_port_unlock();free(text);cJSON_Delete(root);return err;
}
