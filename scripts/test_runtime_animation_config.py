import json,re,tempfile,unittest
from pathlib import Path
from pack_dashboard import pack

class RuntimeSettingsTests(unittest.TestCase):
 def test_every_config_value_has_a_runtime_field_and_editor_control(self):
  root=Path(__file__).resolve().parent.parent
  with tempfile.TemporaryDirectory() as folder:
   output=Path(folder);pack(root/'preview',output/'assets.h')
   header=(output/'animation_settings.h').read_text()
   encoded=re.search(r'static const char schema_json\[\]=(.*);',header)[1]
   fields=json.loads(json.loads(encoded));paths={(f['group'],f['section'],f['key']) for f in fields}
   expected=set()
   for group,name in [('cellular','cellular-automata-config.json'),('boids','boids-config.json'),('fun','fun-faces-config.json')]:
    for key,value in json.loads((root/name).read_text()).items():
     if key=='_comments':continue
     if group=='fun':expected.update((group,key,field) for field in value)
     else:expected.add((group,'',key))
   self.assertEqual(paths,expected)
   for group,section in {(f['group'],f['section']) for f in fields}:
    descriptions=[f['help'] for f in fields if (f['group'],f['section'])==(group,section)]
    self.assertTrue(all(isinstance(text,str) and text.strip() for text in descriptions))
    self.assertEqual(len(descriptions),len(set(descriptions)),f'Repeated descriptions in {group}/{section}')
   for name in ('boids_settings.h','fun_faces_settings.h','cellular_automata_settings.h'):self.assertIn('#include "animation_settings.h"',(output/name).read_text())
