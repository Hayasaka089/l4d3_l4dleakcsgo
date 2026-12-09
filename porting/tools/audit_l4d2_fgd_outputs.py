"""Inventory original FGD outputs including unused inherited/editor-hidden contracts."""
from pathlib import Path
import argparse
import re,json,collections
from l4d2_source_contracts import source_index, inheritance
from audit_l4d2_native_outputs import inventory
ROOT=Path(__file__).resolve().parents[2]
FGD=Path('C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2/bin')
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output-dir', type=Path, default=ROOT/'porting/logs')
output_dir = parser.parse_args().output_dir
output_dir.mkdir(parents=True, exist_ok=True)
def strip_comments(s):
 return re.sub(r'"(?:\\.|[^"\\])*"|//[^\n]*',lambda m:'' if m[0].startswith('//') else m[0],s)
def definitions(path):
 s=strip_comments(path.read_bytes().decode('cp1252',errors='replace'));tokens=list(re.finditer(r'"(?:\\.|[^"\\])*"|@[A-Za-z]+|[\[\]]',s));i=0
 while i<len(tokens):
  m=tokens[i]
  if m[0] not in ['@BaseClass','@PointClass','@SolidClass','@NPCClass','@FilterClass','@MoveClass','@KeyFrameClass']:i+=1;continue
  start=m.start();i+=1
  while i<len(tokens) and tokens[i][0]!='[':i+=1
  if i==len(tokens):break
  begin=tokens[i].start();depth=1;i+=1
  while i<len(tokens) and depth:
   if tokens[i][0]=='[':depth+=1
   elif tokens[i][0]==']':depth-=1
   i+=1
  header=s[start:begin];body=s[begin:tokens[i-1].end()];name=re.search(r'=\s*(\w+)',header)
  if not name:continue
  bases=re.search(r'\bbase\(([^)]*)\)',header)
  yield name[1],dict(kind=m[0],bases=[x.strip() for x in bases[1].split(',')] if bases else [],outputs=[dict(name=n,type=t.strip(),description=d or '') for n,t,d in re.findall(r'\boutput\s+(\w+)\s*\(([^)]*)\)\s*(?::\s*"([^"]*)")?',body,re.I)],file=path.name)
classes={}
for name in ['base.fgd','left4dead2.fgd']:classes.update(dict(definitions(FGD/name)))
texts=[]
for root in ['game/server','game/shared']:
 for p in (ROOT/root).rglob('*.cpp'):texts.append((p,p.read_bytes().decode('latin1')))
registered=collections.defaultdict(list)
for p,s in texts:
 for n in re.findall(r'DEFINE_OUTPUT\s*\([^,]+,\s*"([^"]+)"',s):registered[n.lower()].append(str(p.relative_to(ROOT)))
missing=[]
for cls,c in classes.items():
 for output in c['outputs']:
  output['source_declarations']=sorted(set(registered[output['name'].lower()]))
  if not output['source_declarations']:missing.append(dict(entity=cls,**output))
report=dict(fgd_root=str(FGD),classes=classes,missing_global_declarations=missing,limitation='Global name presence is not entity inheritance or behavior validation; candidates need semantic review.')
index=source_index(ROOT)
native=inventory()
native_by_name=collections.defaultdict(list)
for output in native['outputs']:native_by_name[output['name'].lower()].append(output)

def contract_status(entity, output, chain, declarations, native_records):
 if declarations:
  return 'declaration_found_behavior_pending'
 # The editor advertises this on Targetname, but this retail datamap places
 # it on CGasCan. Do not treat that single record as support on CBaseEntity
 # or exclude a potential gas-can alias from semantic review.
 owners = {owner for record in native_records for owner in record['datamap_owners']}
 if (output['declared_by'] == 'Targetname' and output['name'].lower() == 'onkilled'
     and output['type'].lower() == 'void' and len(native_records) == 1
     and native_records[0]['datamap_owners'] == ['CGasCan']
     and not chain.intersection(owners)):
  return 'editor_inheritance_without_native_base_output'
 return 'source_output_candidate' if entity.lower() in index['links'] else 'source_class_unresolved'

def inherited_fgd_outputs(cls,seen=None):
 seen=set() if seen is None else seen
 if cls in seen or cls not in classes:return {}
 seen.add(cls);result={}
 for base in classes[cls]['bases']:result.update(inherited_fgd_outputs(base,seen))
 for output in classes[cls]['outputs']:result[output['name'].lower()]=dict(declared_by=cls,**output)
 return result


def source_payload_status(declarations, fgd_type):
 if not declarations:
  return 'no_source_declaration'
 candidates = {kind for declaration in declarations
               for kind in declaration['payload_type_candidates']}
 if any(not declaration['payload_type_candidates'] for declaration in declarations):
  return 'source_type_unresolved'
 if len(candidates) != 1:
  return 'source_type_ambiguous'
 if candidates == {'variant'}:
  return 'source_type_runtime_dependent'
 return 'source_type_matches_fgd' if candidates == {fgd_type.lower()} else 'source_type_differs_from_fgd'

contracts=[]
for cls,fgd in classes.items():
 if fgd['kind']=='@BaseClass':continue
 chain=inheritance(index,cls)
 for name,output in inherited_fgd_outputs(cls).items():
  declarations=[dict(owner=owner,**decl) for owner in sorted(chain)
                for decl in index['outputs'].get(owner,()) if decl['name'].lower()==name]
  native_records = native_by_name.get(name, [])
  contracts.append(dict(entity=cls,name=output['name'],fgd_type=output['type'],
                        declared_by=output['declared_by'],source_declarations=declarations,
                        source_payload_status=source_payload_status(declarations, output['type']),
                        original_binary_records=native_records,
                        status=contract_status(cls, output, chain, declarations, native_records)))
report['entity_contracts']=contracts
report['source_payload_summary']=dict(collections.Counter(x['source_payload_status'] for x in contracts))
report['native_binary_sha256']=native['sha256']
report['source_parent_alternatives']={cls:sorted(bases) for cls,bases in index['parents'].items() if len(bases)>1}
report['limitation']+=' Source branches are not preprocessed. Source payload classifications compare declared C++ members against FGD metadata; mismatches and variants require firing-site review. Native records do not establish payload, dispatch or per-class inheritance by name alone.'
(output_dir/'l4d2_fgd_outputs.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
pending = [x for x in contracts if x['status'] in ('source_output_candidate', 'source_class_unresolved')]
editor_only = [x for x in contracts if x['status'] == 'editor_inheritance_without_native_base_output']
(output_dir/'l4d2_fgd_output_entity_candidates.json').write_text(json.dumps([x for x in contracts if not x['source_declarations']],indent=2),encoding='utf-8')
print('FGD classes',len(classes),'direct output declarations',sum(len(x['outputs']) for x in classes.values()),'global missing',len(missing))
print('Concrete inherited contracts',len(contracts),'source candidates',len(pending),
      'editor inheritance without native base output',len(editor_only))
print('Source payload classifications', report['source_payload_summary'])
for m in missing:print(m['entity'],m['name'],m['description'])
