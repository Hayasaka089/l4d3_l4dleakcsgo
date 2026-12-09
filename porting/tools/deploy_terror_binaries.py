"""Deploy available native Terror modules after checking the PE machine type."""
from pathlib import Path
import argparse,hashlib,json,shutil,struct,time
ROOT=Path(__file__).resolve().parents[2]
def machine(path):
 try:
  with Path(path).open('rb') as f:
   if f.read(2)!=b'MZ':return None
   f.seek(0x3c);off=struct.unpack('<I',f.read(4))[0];f.seek(off)
   if f.read(4)!=b'PE\0\0':return None
   return struct.unpack('<H',f.read(2))[0]
 except (OSError,struct.error):return None
MODULES={'tier0':'tier0','vstdlib':'vstdlib','launcher':'launcher','filesystem_stdio':'filesystem','inputsystem':'inputsystem','engine':'engine','materialsystem':'materialsystem','shaderapidx9':'materialsystem/shaderapidx9','stdshader_dx9':'materialsystem/stdshaders','datacache':'datacache','studiorender':'studiorender','soundemittersystem':'soundemittersystem','vscript':'vscript','soundsystem':'soundsystem','vguimatsurface':'vguimatsurface','vgui2':'vgui2/src','localize':'localize','scenefilecache':'scenefilecache','serverbrowser':'serverbrowser','valve_avi':'avi','vphysics':'vphysics','client':'game/client','server':'game/server','matchmaking':'matchmaking'}
def deploy_binaries(dest,configuration='Debug',strict_configuration=False,platforms=None,dry_run=False):
 dest=Path(dest).resolve();report={'game_root':str(dest),'binaries':[],'missing':[],'rejected_architectures':[]}
 selected_platforms=platforms or ['Win32','x64']
 if strict_configuration:
  failures=[]
  for platform,code in [('Win32',0x14c),('x64',0x8664)]:
   if platform not in selected_platforms:continue
   for name,folder in MODULES.items():
    source=ROOT/folder/'build_terror'/platform/configuration/(name+'.dll')
    if machine(source)!=code:failures.append(str(source))
   launcher=ROOT/'launcher_main/build_terror'/platform/configuration/'left4dead3.exe'
   if machine(launcher)!=code:failures.append(str(launcher))
  if failures:raise RuntimeError('Requested configuration is incomplete; no files copied: '+', '.join(failures))
 if dry_run:return {'game_root':str(dest),'configuration':configuration,'platforms':selected_platforms,'strict_configuration':strict_configuration,'dry_run':True,'game_ready':False}

 for platform,code in [('Win32',0x14c),('x64',0x8664)]:
  if platform not in selected_platforms:continue
  suffix=Path('x64') if platform=='x64' else Path('.')
  for name,folder in MODULES.items():
   game_module=name in ['client','server','matchmaking'];base=dest/('left4dead3/bin' if game_module else 'bin')/suffix
   cfgs=[configuration]+[c for c in ['Release','Debug'] if c!=configuration]
   candidates=[ROOT/folder/'build_terror'/platform/cfg/(name+'.dll') for cfg in cfgs]
   candidates += [ROOT/folder/'build_terror'/cfg/(name+'.dll') for cfg in cfgs]
   candidates += [ROOT/'runtime'/('left4dead3/bin' if game_module else 'bin')/suffix/(name+'.dll')]
   if strict_configuration:candidates=[ROOT/folder/'build_terror'/platform/configuration/(name+'.dll')]
   chosen=None
   for p in candidates:
    if not p.is_file():continue
    if machine(p)==code:chosen=p;break
    report['rejected_architectures'].append({'source':str(p),'expected':platform,'actual':machine(p)})
   if chosen is None:report['missing'].append({'module':name+'.dll','platform':platform});continue
   out=base/(name+'.dll');base.mkdir(parents=True,exist_ok=True)
   if out.exists() and out.read_bytes()!=chosen.read_bytes():
    backup=ROOT/'porting/deployment_backup'/time.strftime('%Y%m%d-%H%M%S')/out.relative_to(dest);backup.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(out,backup)
   if chosen.resolve()!=out.resolve():shutil.copy2(chosen,out)
   report['binaries'].append({'source':str(chosen.resolve()),'destination':str(out),'platform':platform,'bytes':out.stat().st_size,'sha256':hashlib.sha256(out.read_bytes()).hexdigest()})
  launcher=ROOT/'launcher_main/build_terror'/platform/configuration/'left4dead3.exe'
  if launcher.is_file() and machine(launcher)==code:
   launcher_out=dest/('left4dead3.exe' if platform=='x64' else 'left4dead3_x86.exe')
   if launcher_out.exists() and launcher_out.read_bytes()!=launcher.read_bytes():
    backup=ROOT/'porting/deployment_backup'/time.strftime('%Y%m%d-%H%M%S')/launcher_out.relative_to(dest);backup.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(launcher_out,backup)
   if launcher.resolve()!=launcher_out.resolve():shutil.copy2(launcher,launcher_out)
   report['binaries'].append({'source':str(launcher),'destination':str(launcher_out),'platform':platform,'bytes':launcher_out.stat().st_size,'sha256':hashlib.sha256(launcher_out.read_bytes()).hexdigest()})
  steam_name='steam_api64.dll' if platform=='x64' else 'steam_api.dll'
  steam_candidates=[ROOT/'runtime/bin'/suffix/steam_name,Path(r'C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2/bin')/steam_name]
  chosen=next((p for p in steam_candidates if p.is_file() and machine(p)==code),None)
  if chosen:
   out=dest/'bin'/suffix/steam_name;out.parent.mkdir(parents=True,exist_ok=True)
   if chosen.resolve()!=out.resolve():shutil.copy2(chosen,out)
   report['binaries'].append({'source':str(chosen),'destination':str(out),'platform':platform,'bytes':out.stat().st_size,'sha256':hashlib.sha256(out.read_bytes()).hexdigest()})
 for name in ['avcodec-63.dll','avformat-63.dll','avutil-61.dll','swscale-10.dll','swresample-7.dll']:
  if 'x64' not in selected_platforms:break
  source=ROOT/'runtime/bin/x64'/name
  if source.is_file() and machine(source)==0x8664:
   out=dest/'bin/x64'/name;out.parent.mkdir(parents=True,exist_ok=True)
   if source.resolve()!=out.resolve():shutil.copy2(source,out)
   report['binaries'].append({'source':str(source),'destination':str(out),'platform':'x64','bytes':out.stat().st_size,'sha256':hashlib.sha256(out.read_bytes()).hexdigest()})
 report['game_ready']=False
 (ROOT/'porting/deployment_binaries.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
 return report
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--game-root',type=Path,default=ROOT.parent/'game');p.add_argument('--configuration',default='Debug',choices=['Debug','Release']);p.add_argument('--strict-configuration',action='store_true');p.add_argument('--platform',action='append',choices=['Win32','x64']);p.add_argument('--dry-run',action='store_true');a=p.parse_args();r=deploy_binaries(a.game_root,a.configuration,a.strict_configuration,a.platform,a.dry_run)
 if a.dry_run:print(json.dumps(r,indent=2))
 else:
  print('Installed native binaries:',len(r['binaries']));print('Missing x64 modules:',', '.join(x['module'] for x in r['missing'] if x['platform']=='x64'))
