import copy
import tempfile
import unittest
from pathlib import Path
from boids_config import load_config, validate, write_header

class BoidsConfigTests(unittest.TestCase):
    def test_defaults_emit_constants(self):
        c = load_config(Path(__file__).resolve().parent.parent)
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / 'boids_settings.h'
            write_header(c, output)
            text = output.read_text()
            self.assertIn('#define BOIDS_COUNT ' + str(c['count']), text)
            self.assertIn('#define BOIDS_COLOR 0x' + c['color'][1:] + 'U', text)
    def test_invalid_config_is_rejected(self):
        c = load_config(Path(__file__).resolve().parent.parent)
        for change in ({'count': 0}, {'count': 97}, {'count': True}, {'count': 1.5}, {'max_speed': float('nan')}, {'max_force': float('inf')}, {'min_speed':20,'max_speed':10}, {'separation_radius':20,'neighbor_radius':10}, {'color': 'red'}, {'color_mode': 'party'}, {'trail_length':17}, {'seed':4294967296}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                validate({**c, **change})
        missing = copy.copy(c)
        missing.pop('count')
        with self.assertRaises(ValueError): validate(missing)

if __name__ == '__main__': unittest.main()
