"""Validated, atomic local Studio animation preferences."""
import json,os,threading
from pathlib import Path
from boids_config import validate as boids_validate,load_config as boids_defaults
from fun_faces_config import validate as fun_validate,load_config as fun_defaults
ROOT=Path(__file__).resolve().parent.parent
FILE=ROOT/'data/animation-config.json'
LOCK=threading.Lock()
def validate(raw):
 if not isinstance(raw,dict) or set(raw)!={'boids','fun'}:raise ValueError('Expected boids and fun animation settings')
 return {'boids':boids_validate(raw['boids']),'fun':fun_validate(raw['fun'])}
def read():
 with LOCK:
  return validate(json.loads(FILE.read_text(encoding='utf-8'))) if FILE.exists() else {'boids':boids_defaults(ROOT),'fun':fun_defaults(ROOT)}
def save(raw):
 value=validate(raw)
 with LOCK:
  FILE.parent.mkdir(parents=True,exist_ok=True)
  temporary=FILE.with_suffix('.tmp')
  temporary.write_text(json.dumps(value),encoding='utf-8');os.replace(temporary,FILE)
 return value
