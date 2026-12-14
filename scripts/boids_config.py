"""Validate the shared Neon Flock configuration and emit firmware constants."""
import json
import math
import re
from pathlib import Path

RANGES = {
    'count': (1, 96, True), 'seed': (1, 4294967295, True), 'update_ms': (16, 100, True),
    'min_speed': (0, 40, False), 'max_speed': (.1, 40, False), 'max_force': (0, 80, False),
    'neighbor_radius': (1, 32, False), 'separation_radius': (0, 32, False),
    'separation_weight': (0, 5, False), 'alignment_weight': (0, 5, False),
    'cohesion_weight': (0, 5, False), 'attractor_weight': (0, 5, False),
    'swirl_weight': (-5, 5, False), 'attractor_radius': (0, 28, False),
    'attractor_period_seconds': (1, 300, False), 'trail_length': (0, 16, True),
    'trail_decay': (0, 1, False), 'wing_span': (0, 2, True),
    'color_cycle_seconds': (0, 300, False), 'brightness': (0, 1, False),
}
COLORS = ('color', 'secondary_color', 'background_color')
MODES = ('solid', 'gradient', 'rainbow')

def validate(config):
    if not isinstance(config, dict):
        raise ValueError('Boids settings must be an object')
    for key, (low, high, integer) in RANGES.items():
        value = config.get(key)
        if type(value) not in (int, float) or not math.isfinite(value) or not low <= value <= high or integer and int(value) != value:
            raise ValueError('Invalid boids setting: ' + key)
    if config['min_speed'] > config['max_speed'] or config['separation_radius'] > config['neighbor_radius']:
        raise ValueError('Boids minimum speed / separation radius exceeds its maximum')
    if config.get('color_mode') not in MODES:
        raise ValueError('Invalid boids color_mode')
    for key in COLORS:
        if not isinstance(config.get(key), str) or not re.fullmatch('#[0-9a-fA-F]{6}', config[key]):
            raise ValueError('Invalid boids color: ' + key)
    return {key: config[key] for key in (*RANGES, *COLORS, 'color_mode')}

def load_config(root):
    return validate(json.loads((Path(root) / 'boids-config.json').read_text(encoding='utf-8')))

def write_header(config, destination):
    config = validate(config)
    lines = ['/* Generated from boids-config.json. */', '#pragma once']
    for key, (_, _, integer) in RANGES.items():
        value = str(int(config[key])) + ('U' if key == 'seed' else '') if integer else repr(float(config[key])) + 'f'
        lines.append('#define BOIDS_' + key.upper() + ' ' + value)
    for key in COLORS:
        lines.append('#define BOIDS_' + key.upper() + ' 0x' + config[key][1:] + 'U')
    lines.append('#define BOIDS_COLOR_MODE ' + str(MODES.index(config['color_mode'])))
    Path(destination).write_text('\n'.join(lines) + '\n', encoding='utf-8')
