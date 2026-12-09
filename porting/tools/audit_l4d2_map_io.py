from pathlib import Path
import sys,re,json,collections,fnmatch,hashlib,argparse
r=Path.cwd();sys.path.insert(0,str(r/'porting/tools'));from prepare_l4d2_maps import blocks,keys
from l4d2_source_contracts import source_index, supports as source_supports
index=source_index(r)
links=index['links']

def supports(entity,name,kind):
 return source_supports(index,entity,name,kind)
report=[]
maps=[]
parser=argparse.ArgumentParser(description='Read-only VMF I/O inventory, including unresolved classes')
parser.add_argument('source',nargs='?',type=Path,default=r/'porting/l4d2_maps/sources')
parser.add_argument('--output-dir',type=Path,default=r/'porting/logs')
args=parser.parse_args()
source=args.source
output_dir=args.output_dir
output_dir.mkdir(parents=True,exist_ok=True)
all_outputs=collections.Counter()
for p in sorted(source.glob('*.vmf')):
 raw=p.read_bytes();t=raw.decode('utf-8-sig');ents=[];targets=collections.defaultdict(list)
 before=len(report);connections=0;unresolved=[];output_uses=collections.Counter()
 for typ,a,b in blocks(t):
  if typ=='entity':
   e=keys(t[a:b]);e['block']=t[a:b];ents.append(e)
   if e.get('targetname'):targets[e['targetname']].append(e)
 for e in ents:
  m=re.search(r'connections\s*\{([^}]+)\}',e['block'])
  if not m:continue
  for out,value in re.findall(r'"([^"]+)"\s+"([^"]*)"',m[1]):
   connections+=1
   parts=value.split('\x1b') if '\x1b' in value else value.split(',',4)
   entity=e.get('classname','')
   supported=supports(entity,out,'output')
   status='declaration_found' if supported is True else 'declaration_not_found' if supported is False else 'source_class_unresolved'
   output_uses[entity.lower(),out.lower(),status]+=1
   if supported is False:report.append(('output',entity,out))
   if len(parts)>1:
    matching=[target for name,group in targets.items() if fnmatch.fnmatchcase(name.lower(),parts[0].lower()) for target in group]
    if not matching and not parts[0].startswith('!'):unresolved.append(parts[0])
    for target in matching:
     if supports(target.get('classname',''),parts[1],'input') is False:report.append(('input',target['classname'],parts[1]))
 all_outputs.update(output_uses)
 maps.append(dict(map=p.stem,sha256=hashlib.sha256(raw).hexdigest(),entities=len(ents),connections=connections,unknown_classes=dict(collections.Counter(e.get('classname','') for e in ents if e.get('classname','').lower() not in links)),unresolved_targets=sorted(set(unresolved)),candidates=[dict(kind=k[0],entity=k[1],name=k[2],uses=v) for k,v in collections.Counter(report[before:]).items()],output_uses=[dict(entity=e,name=n,status=s,uses=v) for (e,n,s),v in sorted(output_uses.items())]))
 print(p.stem,len(ents),connections,flush=True)
(output_dir/'l4d2_all_maps_preservation.json').write_text(json.dumps(dict(source=str(source),maps=maps,static_only=True,all_output_uses=[dict(entity=e,name=n,status=s,uses=v) for (e,n,s),v in sorted(all_outputs.items())],limitation='Source declarations are lexical candidates, not payload, context or dispatch proof.'),indent=2),encoding='utf-8')
counts=collections.Counter(report);print(counts.most_common(35));(output_dir/'l4d2_typed_io_audit.json').write_text(json.dumps([dict(kind=k[0],entity=k[1],name=k[2],uses=v) for k,v in counts.items()],indent=2),encoding='utf-8')
assert sum(all_outputs.values())==sum(row['connections'] for row in maps)
