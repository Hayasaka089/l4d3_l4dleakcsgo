"""Stage authored game content and validated runtime dependencies into ../game."""
from pathlib import Path
import argparse, shutil, json, time
ROOT=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser()
parser.add_argument('--game-root',type=Path,default=ROOT.parent/'game')
parser.add_argument('--l4d2',type=Path,default=Path(r'C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2'))
args=parser.parse_args();dest=args.game_root.resolve();source=ROOT/'runtime/left4dead3'
assert dest != source.resolve() and not dest.is_relative_to(source.resolve())
report={'game_root':str(dest),'files_copied':0,'bytes_copied':0,'l4d2_content_verified':False,'binaries':[]}
for p in source.rglob('*'):
 if not p.is_file():continue
 rel=p.relative_to(source)
 if rel.parts[0]=='bin' or p.suffix.lower() in ['.dll','.exe','.pdb','.lib','.obj']:continue
 out=dest/'left4dead3'/rel;out.parent.mkdir(parents=True,exist_ok=True)
 if rel.as_posix().lower()=='media/valve.bik' and out.exists():continue
 if not out.exists() or (p.stat().st_size,p.stat().st_mtime_ns)!=(out.stat().st_size,out.stat().st_mtime_ns):
  shutil.copy2(p,out);report['files_copied']+=1;report['bytes_copied']+=p.stat().st_size
# Classify actual PE machine types; never infer architecture from a staging folder.
from deploy_terror_binaries import deploy_binaries
report['binaries']=deploy_binaries(dest)['binaries']
template=(source/'gameinfo.template.txt').read_text()
if (args.l4d2/'left4dead2/pak01_dir.vpk').is_file():
 (dest/'left4dead3/gameinfo.txt').write_text(template.replace('@L4D2@',args.l4d2.resolve().as_posix()))
 report['l4d2_content_verified']=True;report['l4d2_path']=str(args.l4d2.resolve())
else:report['missing_content']='Installed L4D2 pak01_dir.vpk was not found; gameinfo template retained.'
# Validate the branch's five required steam.inf fields before declaring deployment usable.
steam_inf=dest/'left4dead3/steam.inf'
required={'PatchVersion','ClientVersion','ServerVersion','ProductName','AppID'}
version_entries=[line.split('=',1) for line in steam_inf.read_text().splitlines() if line.strip() and not line.lstrip().startswith('//')]
if len(version_entries)!=5 or {row[0] for row in version_entries}!=required:
 raise RuntimeError('Terror steam.inf must contain the five unique CS:GO version fields')
report['steam_inf_validated']=True
report['game_ready']=False
(ROOT/'porting/deployment_content.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
