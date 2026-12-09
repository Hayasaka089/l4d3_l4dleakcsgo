from pathlib import Path
import json,re,xml.etree.ElementTree as E
ROOT=Path(__file__).resolve().parents[2]
OLD=Path(r'C:/Users/jeffe/Downloads/l4d3-peru/source-sdk-2013-master/src')
NS={'m':'http://schemas.microsoft.com/developer/msbuild/2003'}
def compiled(p):
 return [(p.parent/e.get('Include').replace('\\','/')).resolve() for e in E.parse(p).findall('.//m:ClCompile',NS) if e.get('Include')]
report={}
for side in ('client','server'):
 p=ROOT/f'game/{side}/{side}_terror.vcxproj'; active=compiled(p);aset=set(active);names={f.name.lower() for f in active};oldactive=compiled(OLD/f'game/{side}/{side}_win64_terror.vcxproj')
 owned=[f for b in (f'game/{side}/terror','game/shared/terror') for f in (OLD/b).rglob('*') if f.is_file() and f.suffix.lower() in ('.cpp','.h')]
 text='\n'.join(f.read_text(errors='replace').lower().replace('\\','/') for f in (ROOT/f'game/{side}').glob('*terror*.vpc'))
 def rel(f):return f.relative_to(OLD).as_posix()
 report[side]={'missing_owned_files':[rel(f) for f in owned if not (ROOT/rel(f)).exists()], 'owned_cpp_outside_project':[rel(f) for f in owned if f.suffix=='.cpp' and (ROOT/rel(f)).resolve() not in aset], 'active_owned_cpp_absent_from_vpc_text':[f.relative_to(ROOT).as_posix() for f in active if '/terror/' in f.as_posix().lower() and f.name.lower() not in text], 'legacy_units_without_same_basename':[{'file':rel(f),'present':(ROOT/rel(f)).exists()} for f in oldactive if f.is_relative_to(OLD) and (ROOT/rel(f)).resolve() not in aset and f.name.lower() not in names]}
report['interpretation']='Static inventory only: a same basename does not prove semantic equivalence, and excluded server-only code in client is expected. Review entity owners and native replacements before enabling files.'
output=ROOT/'porting/terror_source_audit.json';output.write_text(json.dumps(report,indent=2),encoding='utf8'); print(output)
