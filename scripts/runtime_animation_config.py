"""Generate runtime fields and editor constraints from the existing config schemas."""
import json
from pathlib import Path
from boids_config import RANGES, COLORS, MODES
from fun_faces_config import COMMON, FIELDS, COLORS as FUN_COLORS

BORDER_PADDING_MAX = 7
BORDER_PIXELS = 64 * 27
BORDER_PADDING = ('time_border_inner_gap', 'time_border_width', 'time_border_outer_gap')
CELLULAR_INTEGERS = {
    'time_reverse_frames': (0, 120), 'update_ms': (1, 60000), 'time_hold_seconds': (0, 59),
    'clear_every_minutes': (1, 60), 'fade_after_seconds': (0, 86400),
    'fade_duration_seconds': (1, 86400), 'switch_engine_spawn_seconds': (0, 86400),
    **dict.fromkeys((*BORDER_PADDING, 'time_border_chamfer'), (0, BORDER_PADDING_MAX)),
}
CELLULAR_COLORS = ('color', 'gradient_end_color', 'time_border_color')
CELLULAR_GRADIENTS = ('none', 'horizontal', 'vertical', 'both')

def generate(root, destination, cellular, boids, fun):
    configs={'cellular':cellular,'boids':boids,'fun':fun};fields=[]
    comments={g:json.loads((root/name).read_text(encoding='utf-8')).get('_comments',{}) for g,name in [('cellular','cellular-automata-config.json'),('boids','boids-config.json'),('fun','fun-faces-config.json')]}
    def add(group,section,key,prefix,limits=None,choices=None,kind=None):
        value=configs[group][section][key] if section else configs[group][key]
        kind=kind or ('enum' if choices else 'color' if isinstance(value,str) else 'integer' if limits[2] else 'number')
        help_text=comments[group][section][key] if section else comments[group][key]
        field=dict(group=group,section=section,key=key,macro=prefix+key.upper(),kind=kind,min=limits[0] if limits else 0,max=limits[1] if limits else 0,choices=list(choices or []),help=help_text)
        if group=='cellular' and key.startswith('time_border_'):field['default']=value
        fields.append(field)
    for k,v in CELLULAR_INTEGERS.items():add('cellular','',k,'CA_',(*v,True))
    for k in CELLULAR_COLORS:add('cellular','',k,'CA_')
    add('cellular','','gradient','CA_',choices=CELLULAR_GRADIENTS)
    add('cellular','','time_border_pixels','CA_',limits=(0,BORDER_PIXELS),kind='pixels')
    for k,v in RANGES.items():add('boids','',k,'BOIDS_',v)
    for k in COLORS:add('boids','',k,'BOIDS_')
    add('boids','','color_mode','BOIDS_',choices=MODES)
    for section in FIELDS:
        for k,v in {**COMMON,**FIELDS[section]}.items():add('fun',section,k,'FF_'+section.upper()+'_',v)
        for k in (*FUN_COLORS,*(('ink',) if section=='jellyfish' else ())):add('fun',section,k,'FF_'+section.upper()+'_')
    lines=['#pragma once','#include <stdint.h>','#include <stddef.h>','typedef struct {']
    types={'number':'float','pixels':'const char *'}
    for f in fields:lines.append(types.get(f['kind'],'uint32_t')+' '+f['macro'].lower()+';')
    lines+=['} animation_values_t;','extern animation_values_t animation_values;']
    for f in fields:lines.append('#define '+f['macro']+' (animation_values.'+f['macro'].lower()+')')
    lines+=['#ifdef ANIMATION_CONFIG_IMPLEMENTATION','static const animation_values_t defaults={']
    for f in fields:
        value=configs[f['group']][f['section']][f['key']] if f['section'] else configs[f['group']][f['key']]
        literal=str(f['choices'].index(value)) if f['kind']=='enum' else '0x'+value[1:]+'U' if f['kind']=='color' else json.dumps(value)
        lines.append('.'+f['macro'].lower()+'='+literal+',')
    lines+=['};','static const field_t fields[]={']
    for f in fields:
        fallback=json.dumps(json.dumps(f['default'])) if 'default' in f else 'NULL'
        lines.append('{'+','.join([json.dumps(f[k]) for k in ('group','section','key','kind')])+',offsetof(animation_values_t,'+f['macro'].lower()+'),'+str(f['min'])+','+str(f['max'])+','+json.dumps('|'.join(f['choices']))+','+fallback+'},')
    lines+=['};','static const char schema_json[]='+json.dumps(json.dumps(fields))+';','static const char default_json[]='+json.dumps(json.dumps(configs))+';','#endif']
    (destination/'animation_settings.h').write_text('\n'.join(lines),encoding='utf-8')
    for name in ('cellular_automata_settings.h','boids_settings.h','fun_faces_settings.h'):
        p=destination/name;s=p.read_text();p.write_text('#ifdef ESP_PLATFORM\n#include "animation_settings.h"\n#else\n'+s+'\n#endif\n')
