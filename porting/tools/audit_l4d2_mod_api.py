"""Static inventory against supplied L4D2 API/convar references. Presence is not runtime parity."""
from pathlib import Path
import re,json
ROOT=Path(__file__).resolve().parents[2]
ATTACH=Path('C:/Users/GUSTAVO POLONIO/.codex/attachments')
api=(ATTACH/'748bdb75-0bcd-4118-a6ed-085b4c66e722/Texto pegado.txt').read_text(encoding='utf-8',errors='replace')
cvars=(ATTACH/'d42795f3-9a99-47d5-88d4-2cb0ab7f16d1/Texto pegado.txt').read_text(encoding='utf-8',errors='replace')
functions=set(re.findall(r'^([A-Za-z_][A-Za-z_0-9]*)\t(?:[A-Za-z_][A-Za-z_0-9<>]*\s+)?[A-Za-z_][A-Za-z_0-9]*\(',api,re.M))
convars=set(re.findall(r'^([A-Za-z_][A-Za-z_0-9]*)\t[^\r\n]+',cvars,re.M))
import subprocess
listing=subprocess.check_output(['rg','--files','game/server','game/shared','game/client','engine','filesystem','vscript','-g','*.cpp','-g','*.h','-g','*.nut','-g','!**/build_terror/**','-g','!**/_vpc_/**','-g','!**/generated*/**'],cwd=ROOT,text=True)
paths=[ROOT/p for p in listing.splitlines()]
wanted=functions|convars
index={name:[] for name in wanted}
for p in paths:
 text=p.read_text(encoding='latin1')
 tokens=set(re.findall(r'[A-Za-z_][A-Za-z_0-9]*',text))
 for name in wanted.intersection(tokens):
  if len(index[name])<8:index[name].append(str(p.relative_to(ROOT)))
def occurrences(names):
 return [{'name':name,'status':'source_reference_only' if index[name] else 'no_source_reference_found','files':index[name]} for name in sorted(names)]
report={'scope':'Static source reference inventory, not registration availability, signature validation or behavioral equivalence. Includes CS sources and inactive branches; matches are candidates for manual inspection.','api':occurrences(functions),'console':occurrences(convars),'priorities':['VScript registration and signatures','Director script scopes/callbacks and mutation options','Map entities and I/O','VPK/addon precedence and sound/particle manifests','Weapon scripts, animation events, materials and model formats','Run original maps and representative script/model/sound/weapon mods']}
for kind in ('api','console'):
 rows=report[kind];report[kind+'_counts']={'reference_names':len(rows),'no_source_reference_found':sum(r['status']=='no_source_reference_found' for r in rows)}
(ROOT/'porting/l4d2_mod_api_inventory.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps({k:v for k,v in report.items() if k.endswith('_counts')},indent=2))
