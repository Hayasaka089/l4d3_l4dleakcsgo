from pathlib import Path
import os,sys,xml.etree.ElementTree as ET,json
ROOT=Path(__file__).resolve().parents[2]
NS={'m':'http://schemas.microsoft.com/developer/msbuild/2003'}
ET.register_namespace('',NS['m'])
sdk=Path(r'C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x86')
normalized=[]
for p in ROOT.rglob('*_terror*.vcxproj'):
 if 'porting' in p.relative_to(ROOT).parts:continue
 if len(sys.argv)>1 and p.relative_to(ROOT).as_posix() not in sys.argv[1:]:continue
 text=p.read_text(encoding='utf-8-sig')
 if '<TerrorUnifiedProject>true</TerrorUnifiedProject>' in text:
  normalized.append(p.relative_to(ROOT).as_posix());continue
 text=__import__('re').sub(r'generated_proto(?!_terror)', 'generated_proto_terror', text)
 p.write_text(text,encoding='utf-8')
 tree=ET.parse(p);root=tree.getroot();rel=p.relative_to(ROOT).as_posix()
 # Emit VS2022 settings in project XML, not just command-line overrides.
 root.set('ToolsVersion','Current')
 for node in tree.findall('.//m:PlatformToolset',NS):node.text='v143'
 globals_group=tree.find("m:PropertyGroup[@Label='Globals']",NS)
 if globals_group is None:globals_group=ET.SubElement(root,'{'+NS['m']+'}PropertyGroup',{'Label':'Globals'})
 for name,value in [('WindowsTargetPlatformVersion','10.0.26100.0'),('VCProjectVersion','17.0')]:
  node=globals_group.find('m:'+name,NS)
  if node is None:node=ET.SubElement(globals_group,'{'+NS['m']+'}'+name)
  node.text=value
 x64=any(x.text=='x64' for x in tree.findall('.//m:Platform',NS))
 libdir=ROOT/('runtime/lib/x64' if x64 else 'runtime/lib')
 libdir.mkdir(parents=True,exist_ok=True)
 sdk=Path(r'C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um')/('x64' if x64 else 'x86')
 types=[x.text for x in tree.findall('.//m:ConfigurationType',NS)]
 static='StaticLibrary' in types
 app='Application' in types
 game=rel.startswith('game/') or rel.startswith('matchmaking/')
 dest=ROOT/'runtime' if app else ROOT/('runtime/left4dead3/bin' if game else 'runtime/bin')
 if x64:dest=ROOT/'runtime/x64' if app else ROOT/('runtime/left4dead3/bin/x64' if game else 'runtime/bin/x64')
 dest.mkdir(parents=True,exist_ok=True)
 def relative(path):return '$(ProjectDir)'+os.path.relpath(path,p.parent).replace('/','\\')
 # Keep every project intermediates isolated from native CSGO counterparts.
 for name in ['OutDir','IntDir']:
  for node in tree.findall('.//m:'+name,NS):node.text='$(ProjectDir)build_terror\\$(Platform)\\$(Configuration)\\'
 for node in tree.findall('.//m:Library',NS):
  inc=node.get('Include','');name=inc.replace('\\','/').split('/')[-1]
  if (libdir/name).is_file():node.set('Include',os.path.relpath(libdir/name,p.parent))
 if static:
  for node in tree.findall('.//m:Lib/m:OutputFile',NS):node.text=relative(libdir)+'\\$(TargetName).lib'
 for item in tree.findall('.//m:CustomBuild',NS):
  if not item.get('Include','').endswith('.proto'):continue
  out='$(ProjectDir)generated_proto_terror'
  args=['"'+relative(ROOT/'devtools/bin/protoc.exe')+'"']
  source_parent=(p.parent/item.get('Include').replace('\\','/')).resolve().parent
  own=source_parent.relative_to(ROOT).as_posix()
  for directory in [own,'common','gcsdk','game/shared','game/shared/cstrike15','thirdparty/protobuf-2.5.0/src']:
   args.append('"--proto_path=$(TerrorSourceRoot)'+directory+'"')
  args+=['"--cpp_out='+out+'"','"%(FullPath)"']
  for command in item.findall('m:Command',NS):command.text='if not exist "'+out+'" mkdir "'+out+'"\n'+' '.join(args)
 for item in tree.findall('.//m:CustomBuild',NS):
  if item.get('Include','').lower().endswith('.nut'):
   for command in item.findall('m:Command',NS):
    command.text='powershell.exe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "'+relative(ROOT/'porting/tools/texttoarray.ps1')+'" "%(FullPath)" g_Script_%(Filename) "$(IntDir)%(Filename)_nut.h"'
   for dependency in item.findall('m:AdditionalInputs',NS):
    dependency.text=relative(ROOT/'porting/tools/texttoarray.ps1')
 for item in tree.findall('.//m:CustomBuild',NS):
  if item.get('Include','').lower().endswith('.masm'):
   for command in item.findall('m:Command',NS):
    command.text='"$(VCToolsInstallDir)bin/Hostx64/x64/ml64.exe" /nologo /c /Fo"$(IntDir)%(Filename).obj" "%(FullPath)"'
 for node in tree.findall('.//m:AdditionalDependencies',NS):
  if node.text:
   parts=node.text.split(';')
   for i,part in enumerate(parts):
    norm=part.replace('\\','/');name=norm.split('/')[-1]
    if name.lower()=='cryptlib.lib':parts[i]='$(TerrorSourceRoot)runtime\\lib\\$(Platform)\\$(Configuration)\\cryptlib.lib'
    elif ('dx9sdk/lib/' in norm.lower() or 'thirdparty/dxsdk/lib/' in norm.lower()) and (sdk/name).is_file():parts[i]=name
    elif (libdir/name).is_file():parts[i]=relative(libdir/name)
   node.text=';'.join(parts)
 for node in tree.findall('.//m:ImportLibrary',NS):
  if node.text:node.text=relative(libdir)+'\\$(TargetName).lib'
 for kind in ['PreBuildEvent','PreLinkEvent','PostBuildEvent']:
  for node in tree.findall('.//m:'+kind,NS):
   for ch in list(node):node.remove(ch)
   text='echo Native Terror build event'
   if kind=='PostBuildEvent' and not static:text='copy /y "$(TargetPath)" "'+relative(dest)+'\\$(TargetFileName)"'
   ET.SubElement(node,'{'+NS['m']+'}Command').text=text
 for node in tree.findall('.//m:ClCompile',NS):
  value=node.get('Include','')
  if value:
   value=value.replace('tier0\\memoverride.cpp','tier0\\memoverride_terror.cpp').replace('$SRVSRCDIR','.')
   node.set('Include',value)
   if not x64 and value.replace('\\','/').split('/')[-1].lower() in ['xzip.cpp','xunzip.cpp']:
    key='{'+NS['m']+'}PreprocessorDefinitions'
    meta=node.find(key)
    if meta is None:meta=ET.SubElement(node,key)
    meta.text='_USE_32BIT_TIME_T;%(PreprocessorDefinitions)' 
 if rel.startswith(('game/client/','launcher/')):
  for node in tree.findall('.//m:PreprocessorDefinitions',NS):
   if node.text:node.text=';'.join(part for part in node.text.split(';') if part.strip()!='INCLUDE_SCALEFORM')
 # Terror uses the branch's bundled STB compressor instead of absent NVIDIA binaries.
 if rel.startswith('bitmap/'):
  for parent in tree.iter():
   for item in list(parent):
    if item.tag.endswith('Library') and item.get('Include','').replace('\\','/').lower().endswith(('/nvtc64.lib','/nvtc.lib')):parent.remove(item)
 # Each Terror HUD/entity has a single owner; keep native GameUI out of its own UI module.
 if rel.startswith('game/client/'):
  excluded_client=['../shared/cstrike15/infernoshared.cpp', '../shared/cstrike15/molotov_projectile.cpp', 'cstrike15/cs_hud_chat.cpp', 'cstrike15/cs_hud_scope.cpp', 'cstrike15/cs_hud_weaponselection.cpp', 'cstrike15/effects/c_chicken.cpp', 'cstrike15/effects/clientinferno.cpp']
  for parent in tree.iter():
   for item in list(parent):
    name=item.get('Include','').replace('\\','/').lower()
    if item.tag.endswith('ClCompile') and (name.startswith(('cstrike15/gameui/','cstrike15/scaleform/')) or name in excluded_client):parent.remove(item)
 if rel.startswith('game/server/'):
  for parent in tree.iter():
   for item in list(parent):
    if item.tag.endswith('ClCompile') and item.get('Include','').replace('\\','/').lower() in ['player_pickup.cpp','../shared/cstrike15/molotov_projectile.cpp','../shared/cstrike15/infernoshared.cpp']:parent.remove(item)
  for item in tree.findall('.//m:ClCompile',NS):
   name=item.get('Include','').replace('\\','/').lower()
   if name in ['player_pickup.cpp','../shared/cstrike15/player_pickup.cpp']:
    key='{'+NS['m']+'}ObjectFileName';meta=item.find(key)
    if meta is None:meta=ET.SubElement(item,key)
    meta.text='$(IntDir)'+('native_server_player_pickup.obj' if name=='player_pickup.cpp' else 'native_cs_player_pickup.obj')
 # Keep superseded SDK2013 implementations out of every regenerated Terror target.
 if rel.startswith('game/'):
  excluded=['../shared/terror/terror_usermessages.cpp']
  for parent in tree.iter():
   for item in list(parent):
    if item.tag.endswith('ClCompile') and item.get('Include','').replace('\\','/').lower() in excluded:parent.remove(item)
 # Terror replaces these two entity implementations; never compile both owners.
 if rel.startswith('game/server/'):
  for parent in tree.iter():
   for item in list(parent):
    if item.tag.endswith('ClCompile') and item.get('Include','').replace('\\','/').lower() in ['cstrike15/effects/chicken.cpp','cstrike15/effects/inferno.cpp']:parent.remove(item)
 tree.write(p,encoding='utf-8',xml_declaration=True);normalized.append(rel)
(ROOT/'porting/normalized_projects.json').write_text(json.dumps(normalized,indent=2))
print('Normalized '+str(len(normalized))+' Terror projects; original CSGO projects untouched.')
