"""Validate the shared whimsical face settings and emit their firmware header."""
import json
import math
import re
from pathlib import Path

COMMON = {'speed': (0, 4, False), 'cycle_seconds': (0, 300, False)}
FIELDS = {
    'lava': {'count': (2, 8, True), 'size': (4, 14, False), 'wobble': (0, 16, False), 'threshold': (0.5, 4, False)},
    'warp': {'count': (8, 128, True), 'spread': (12, 48, False), 'trail': (0, 8, False), 'twist': (-2, 2, False)},
    'jellyfish': {'count': (1, 6, True), 'size': (3, 9, False), 'tentacles': (2, 6, True), 'tentacle_length': (4, 22, True), 'sway': (0, 6, False), 'bubbles': (0, 32, True)},
    'fireworks': {'count': (1, 5, True), 'particles': (8, 48, True), 'burst_seconds': (1.5, 8, False), 'size': (8, 32, False), 'gravity': (0, 20, False), 'trail': (0, 5, True)},
}
COLORS = ('background', 'color', 'secondary', 'highlight')


def validate(config):
    if not isinstance(config, dict) or set(config) - set(FIELDS) - {'_comments'}:
        raise ValueError('Invalid fun face configuration')
    result = {}
    for kind, fields in FIELDS.items():
        value = config.get(kind)
        fields = {**COMMON, **fields}
        colors = (*COLORS, 'ink') if kind == 'jellyfish' else COLORS
        if not isinstance(value, dict) or set(value) != set(fields) | set(colors):
            raise ValueError('Missing or unknown fun face setting: ' + kind)
        for key, (low, high, integer) in fields.items():
            number = value[key]
            if type(number) not in (int, float) or not math.isfinite(number) or not low <= number <= high or integer and int(number) != number:
                raise ValueError('Invalid fun face setting: ' + kind + '.' + key)
        for key in colors:
            if not isinstance(value[key], str) or not re.fullmatch(r'#[0-9a-fA-F]{6}', value[key]):
                raise ValueError('Invalid fun face color: ' + kind + '.' + key)
        result[kind] = dict(value)
    return result


def load_config(root):
    return validate(json.loads((Path(root) / 'fun-faces-config.json').read_text(encoding='utf-8')))


def write_header(config, destination):
    config = validate(config)
    lines = ['/* Generated from fun-faces-config.json. */', '#pragma once']
    for kind, value in config.items():
        fields = {**COMMON, **FIELDS[kind]}
        for key, setting in value.items():
            literal = '0x' + setting[1:] + 'U' if key in (*COLORS, 'ink') else str(int(setting)) if fields[key][2] else repr(float(setting)) + 'f'
            lines.append('#define FF_' + kind.upper() + '_' + key.upper() + ' ' + literal)
    Path(destination).write_text('\n'.join(lines) + '\n', encoding='utf-8')
