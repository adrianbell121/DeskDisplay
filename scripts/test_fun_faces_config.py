import copy
import tempfile
import unittest
from pathlib import Path
from fun_faces_config import load_config, validate, write_header


class FunFacesConfigTests(unittest.TestCase):
    def setUp(self):
        self.config = load_config(Path(__file__).resolve().parent.parent)

    def test_valid_config_and_generated_settings(self):
        with tempfile.TemporaryDirectory() as folder:
            target = Path(folder) / 'settings.h'
            write_header(self.config, target)
            header = target.read_text()
            self.assertIn('#define FF_LAVA_COUNT 5', header)
            self.assertIn('#define FF_WARP_COLOR 0x4aeaffU', header)
            self.assertIn('#define FF_JELLYFISH_SPEED 0.8f', header)
            self.assertNotIn('_comments', header)

    def test_rejects_bad_types_ranges_missing_and_unknown_settings(self):
        for kind, key, value in [('lava', 'count', 1), ('warp', 'count', 129), ('lava', 'size', float('nan')), ('lava', 'speed', True), ('lava', 'speed', float('inf')), ('jellyfish', 'tentacles', 2.5), ('fireworks', 'burst_seconds', 0), ('warp', 'twist', 3), ('jellyfish', 'color', 'pink')]:
            config = copy.deepcopy(self.config)
            config[kind][key] = value
            with self.subTest(kind=kind, key=key, value=value), self.assertRaises(ValueError):
                validate(config)
        for change in ['missing', 'extra']:
            config = copy.deepcopy(self.config)
            if change == 'missing': del config['lava']['count']
            else: config['lava']['typo'] = 2
            with self.assertRaises(ValueError): validate(config)

    def test_zero_motion_and_optional_effects_are_valid(self):
        for kind,key in [('lava','highlight'),('jellyfish','ink')]:
            bad=copy.deepcopy(self.config);bad[kind][key]='white'
            with self.assertRaises(ValueError):validate(bad)
        for value in self.config.values():
            value['speed'] = 0
            value['cycle_seconds'] = 0
        self.config['jellyfish']['bubbles'] = 0
        self.config['fireworks']['trail'] = 0
        self.config['warp']['twist'] = -2
        self.assertEqual(validate(self.config), self.config)


if __name__ == '__main__': unittest.main()
