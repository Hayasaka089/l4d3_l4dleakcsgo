from pathlib import Path
import copy, json, os, re, shutil, sys, uuid, hashlib
import xml.etree.ElementTree as E

ROOT=Path(__file__).resolve().parents[2]
URI='http://schemas.microsoft.com/developer/msbuild/2003'
N={'m':URI}; E.register_namespace('',URI)
Q=lambda s:'{'+URI+'}'+s
ARCHES=('Win32','x64')
CONFIGS=('Debug','Release')
ARCHIVE=ROOT/'porting/project_archive/2026-10-23-consolidation'

def write_if_changed(path,data):
 if not path.exists() or path.read_bytes()!=data:path.write_bytes(data)

def save(path,root):
 E.indent(root,space='  ')
 write_if_changed(path,E.tostring(root,encoding='utf-8',xml_declaration=True))

def backup(path):
 target=ARCHIVE/path.relative_to(ROOT)
 if not target.exists():
  target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)

def cfgs(root):return {x.get('Include') for x in root.findall('m:ItemGroup/m:ProjectConfiguration',N)}
def tag(e):return e.tag.rsplit('}',1)[-1]
def condition_arches(condition):
 # MSBuild surrounds the left operand with quotes, e.g. '$(Platform)'=='x64'.
 combined=r"\$\(Configuration\)\s*\|\s*\$\(Platform\)\s*['\"]?\s*==\s*['\"][^'\"]*\|([^'\"]+)"
 return re.findall(combined,condition)+re.findall(r"\$\(Platform\)\s*['\"]?\s*==\s*['\"]([^'\"]+)",re.sub(combined,'',condition))
def cond(e,platform):
 p="'$(Platform)'=='"+platform+"'"
 if platform in condition_arches(e.get('Condition','')):return
 e.set('Condition','('+e.get('Condition')+') And ('+p+')' if e.get('Condition') else p)

def adapt(root,src,dst):
 out=copy.deepcopy(root)
 for node in out.iter():
  for key,val in list(node.attrib.items()):
   if key=='Condition' or tag(node)=='ProjectConfiguration':node.set(key,val.replace(src,dst))
  if tag(node)=='Platform' and node.text==src:node.text=dst
  if node.text and tag(node)=='PreprocessorDefinitions':
   defs=node.text.split(';')
   remove={'COMPILER_MSVC32','COMPILER_MSVC64','PLATFORM_64BITS','WIN64','_WIN64'}
   defs=[d for d in defs if d not in remove]
   defs+=['COMPILER_MSVC64','PLATFORM_64BITS','WIN64','_WIN64'] if dst=='x64' else ['COMPILER_MSVC32']
   node.text=';'.join(defs)
  if tag(node)=='TargetMachine':node.text='MachineX64' if dst=='x64' else 'MachineX86'
  if tag(node)=='EnableEnhancedInstructionSet':node.text='NotSet' if dst=='x64' else 'StreamingSIMDExtensions2'
  if node.text and tag(node) in ('AdditionalDependencies','AdditionalLibraryDirectories','ImportLibrary'):
   if dst=='Win32':node.text=node.text.replace('\\x64\\','\\').replace('/x64/','/')
   else:
    node.text=re.sub(r'(lib[\\/](?:public|common))(?![\\/]x64)([\\/])',r'\1\2x64\2',node.text)
  if tag(node)=='Library':
   value=node.get('Include','')
   if dst=='Win32':value=value.replace('\\x64\\','\\').replace('/x64/','/')
   else:value=re.sub(r'(lib[\\/](?:public|common))(?![\\/]x64)([\\/])',r'\1\2x64\2',value)
   node.set('Include',value)
 return out

def signature(node):
 return (node.tag,tuple(sorted(node.attrib.items())),(node.text or '').strip(),tuple(signature(x) for x in node))

def merge(win,x64):
 def belongs(node,platform):
  condition=node.get('Condition','')
  return all(value==platform for value in condition_arches(condition))
 def filter_metadata(node,platform):
  for child in list(node):
   if not belongs(child,platform):node.remove(child)
   else:filter_metadata(child,platform)
 out=E.Element(win.tag,win.attrib)
 groups=E.SubElement(out,Q('ItemGroup'),{'Label':'ProjectConfigurations'})
 for platform,src in zip(ARCHES,(win,x64)):
  for x in src.findall('m:ItemGroup/m:ProjectConfiguration',N):
   if x.get('Include','').endswith('|'+platform):groups.append(copy.deepcopy(x))
 out.append(copy.deepcopy(win.find("m:PropertyGroup[@Label='Globals']",N)))
 for import_name in ('Microsoft.Cpp.Default.props','Microsoft.Cpp.props'):
  imp=next(x for x in win if tag(x)=='Import' and x.get('Project','').endswith(import_name))
  out.append(copy.deepcopy(imp))
  if import_name.endswith('Default.props'):
   for platform,src in zip(ARCHES,(win,x64)):
    for x in src.findall("m:PropertyGroup[@Label='Configuration']",N):
     if belongs(x,platform):out.append(copy.deepcopy(x))
 for platform,src in zip(ARCHES,(win,x64)):
  for x in src:
   kind=tag(x)
   if kind=='ImportGroup' and x.get('Label')=='PropertySheets' and belongs(x,platform):
    c=copy.deepcopy(x);cond(c,platform);out.append(c)
   if kind=='PropertyGroup' and x.get('Label') not in ('Globals','Configuration') and belongs(x,platform):
    c=copy.deepcopy(x);cond(c,platform);out.append(c)
   if kind=='ItemDefinitionGroup' and belongs(x,platform):
    c=copy.deepcopy(x);cond(c,platform);out.append(c)
 entries={}
 for platform,src in zip(ARCHES,(win,x64)):
  for group in src.findall('m:ItemGroup',N):
   if group.get('Label')=='ProjectConfigurations' or not belongs(group,platform):continue
   for item in group:
    if tag(item)=='ProjectReference' or not belongs(item,platform):continue
    c=copy.deepcopy(item);filter_metadata(c,platform)
    if group.get('Condition'):c.set('Condition','('+group.get('Condition')+') And ('+c.get('Condition','true')+')')
    key=(item.tag,item.get('Include'),item.get('Update'),item.get('Remove'))
    entries.setdefault(key,{})[platform]=c
 group=E.SubElement(out,Q('ItemGroup'))
 for pair in entries.values():
  if len(pair)==2 and signature(pair['Win32'])==signature(pair['x64']):group.append(pair['Win32']);continue
  if len(pair)==2 and all(not x.get('Condition') for x in pair.values()):
   a,b=pair['Win32'],pair['x64']
   if a.attrib==b.attrib:
    c=E.SubElement(group,a.tag,a.attrib)
    identical=set(signature(x) for x in a)&set(signature(x) for x in b)
    for x in a:
     if signature(x) in identical:c.append(copy.deepcopy(x))
    for platform,item in pair.items():
     for x in item:
      if signature(x) not in identical:
       meta=copy.deepcopy(x);cond(meta,platform);c.append(meta)
    continue
  for platform,item in pair.items():cond(item,platform);group.append(item)
 out.append(copy.deepcopy(next(x for x in win if tag(x)=='Import' and x.get('Project','').endswith('Microsoft.Cpp.targets'))))
 return out

# Only Terror build metadata is consolidated. Engine/game source and native VPCs stay in place.
paths=[p for p in ROOT.rglob('*_terror*.vcxproj') if not {'porting','runtime'} & set(p.relative_to(ROOT).parts) and 'vpcverify' not in p.name and p.name.lower()!='gameui_terror_win64.vcxproj']
families={}
for p in paths:
 canonical=re.sub(r'_terror(?:_win64(?:_x64)?|_x64)(?=\.vcxproj$)','_terror',p.name)
 families.setdefault(p.with_name(canonical),[]).append(p)
selected=[]
for path,variants in sorted(families.items()):
 root_pairs=[(variant,E.parse(variant).getroot()) for variant in variants]
 win_pair=next(((variant,root) for variant,root in root_pairs if variant==path and 'Release|Win32' in cfgs(root)),None)
 if win_pair is None:win_pair=next(((variant,root) for variant,root in root_pairs if 'Release|Win32' in cfgs(root)),None)
 x64_pair=next(((variant,root) for variant,root in root_pairs if (win_pair is None or variant!=win_pair[0]) and 'Release|x64' in cfgs(root)),None)
 if win_pair is not None and x64_pair is not None:
  # Prefer freshly generated architecture-specific VPC outputs over a stale
  # already-merged project; the latter can hide missing server x64 settings.
  root=merge(win_pair[1],x64_pair[1])
 else:
  roots=[root for _,root in root_pairs]
  existing=next((root for root in roots if len(cfgs(root))==4),None)
  if existing is not None:root=copy.deepcopy(existing)
  else:
   win=next((root for root in roots if 'Release|Win32' in cfgs(root)),None)
   x64=next((root for root in roots if 'Release|x64' in cfgs(root)),None)
   if win is None:win=adapt(x64,'x64','Win32')
   if x64 is None:x64=adapt(win,'Win32','x64')
   root=merge(win,x64)
 if path.exists():backup(path)
 globals_=root.find("m:PropertyGroup[@Label='Globals']",N)
 if globals_ is None:globals_=E.SubElement(root,Q('PropertyGroup'),{'Label':'Globals'})
 name=path.stem.removesuffix('_terror')
 # VPC's Windows skeleton uses memoverride.cpp. Preserve the existing Terror
 # allocator adaptation when regenerating projects from either architecture.
 for node in root.findall('.//m:ClCompile',N):
  source=node.get('Include','')
  if source.lower().endswith('tier0\\memoverride.cpp'):
   replacement=source[:-len('memoverride.cpp')]+'memoverride_terror.cpp'
   if not (path.parent/replacement).is_file():raise RuntimeError('Missing Terror allocator: '+replacement)
   node.set('Include',replacement)
 for k,v in [('ProjectName',name+' (Terror)'),('TerrorUnifiedProject','true'),('WindowsTargetPlatformVersion','10.0.26100.0'),('VCProjectVersion','17.0')]:
  x=globals_.find('m:'+k,N)
  if x is None:x=E.SubElement(globals_,Q(k))
  x.text=v
 # Use architecture-selected Windows SDK import libraries, never legacy x86 DirectX libs.
 sdk_libs={'dsound.lib','dxguid.lib','dinput8.lib','d3d9.lib','dxgi.lib','d3d11.lib'}
 for node in root.iter():
  if tag(node)=='Library':
   value=node.get('Include','');base=value.replace('\\','/').rsplit('/',1)[-1].lower()
   if base in sdk_libs:node.set('Include',base)
  elif tag(node)=='AdditionalDependencies' and node.text:
   node.text=';'.join(part.replace('\\','/').rsplit('/',1)[-1] if part.replace('\\','/').rsplit('/',1)[-1].lower() in sdk_libs else part for part in node.text.split(';'))
  elif tag(node)=='AdditionalLibraryDirectories' and node.text:
   node.text=';'.join(part for part in node.text.split(';') if 'dx9sdk' not in part.lower() and 'dxsdk' not in part.lower())
 # The genuine architecture-specific D3DX9 helper supports Debug and Release callers.
 for node in root.findall('.//m:AdditionalDependencies',N):
  if node.text:node.text=';'.join('$(TerrorSourceRoot)runtime/lib/$(Platform)/sdk/d3dx9.lib' if part.replace('\\','/').rsplit('/',1)[-1].lower() in ('d3dx9.lib','d3dx9d.lib') else part for part in node.text.split(';'))
 for node in root.findall('.//m:OutDir',N):node.text='$(ProjectDir)build_terror\\$(Platform)\\$(Configuration)\\'
 shared_directory=sum(other.parent==path.parent for other in families)>1
 for node in root.findall('.//m:IntDir',N):node.text='$(ProjectDir)build_terror\\'+('$(MSBuildProjectName)\\' if shared_directory else '')+'$(Platform)\\$(Configuration)\\'
 if name=='launcher_main':
  if not any(x.get('Include','')=='launcher_main_terror.rc' for x in root.findall('.//m:ResourceCompile',N)):
   E.SubElement(E.SubElement(root,Q('ItemGroup')),Q('ResourceCompile'),{'Include':'launcher_main_terror.rc'})
 if name=='vscript':
  # Adopted Squirrel 3.2/Lua provider must match Terror game DLL interface ABI.
  for node in root.findall('.//m:PreprocessorDefinitions',N):
   defs=[d for d in (node.text or '').split(';') if d not in ('CSTRIKE15','TERROR')]
   defs=[{'VPCGAME=csgo':'VPCGAME=terror','VPCGAMECAPS=CSGO':'VPCGAMECAPS=TERROR'}.get(d,d) for d in defs]
   node.text=';'.join(['TERROR']+defs)
 if name=='engine':
  sdk_prefix='$(WindowsSdkDir)Include\\$(WindowsTargetPlatformVersion)\\shared;$(WindowsSdkDir)Include\\$(WindowsTargetPlatformVersion)\\um;'
  for directory in root.findall('.//m:AdditionalIncludeDirectories',N):
   if not (directory.text or '').startswith(sdk_prefix):directory.text=sdk_prefix+(directory.text or '')
  for node in root.findall('.//m:DebugInformationFormat',N):node.text='ProgramDatabase'
  for node in root.findall('.//m:ProgramDataBaseFileName',N):node.text='$(IntDir)engine.compile.pdb'
  host=globals_.find('m:PreferredToolArchitecture',N)
  if host is None:host=E.SubElement(globals_,Q('PreferredToolArchitecture'))
  host.text='x64'
  for compile_group in root.findall('m:ItemDefinitionGroup/m:ClCompile',N):
   sync=compile_group.find('m:ForceSynchronousPDBWrites',N)
   if sync is None:sync=E.SubElement(compile_group,Q('ForceSynchronousPDBWrites'))
   sync.text='true'
 for node in root.findall('.//m:Lib/m:OutputFile',N):node.text='$(TerrorSourceRoot)runtime\\lib\\$(Platform)\\$(Configuration)\\$(TargetName).lib'
 for node in root.findall('.//m:Link/m:ImportLibrary',N):node.text='$(TerrorSourceRoot)runtime\\lib\\$(Platform)\\$(Configuration)\\$(TargetName).lib'
 if any(x.text=='StaticLibrary' for x in root.findall('.//m:ConfigurationType',N)):
  pg=root.find("m:PropertyGroup[@Label='TerrorLibraryOutput']",N)
  if pg is None:
   pg=E.Element(Q('PropertyGroup'),{'Label':'TerrorLibraryOutput'});root.insert(list(root).index(next(x for x in root if tag(x)=='Import' and x.get('Project','').endswith('Microsoft.Cpp.targets'))),pg)
  root.remove(pg);root.insert(list(root).index(next(x for x in root if tag(x)=='Import' and x.get('Project','').endswith('Microsoft.Cpp.targets'))),pg)
  for child in list(pg):pg.remove(child)
  E.SubElement(pg,Q('OutDir')).text='$(TerrorSourceRoot)runtime\\lib\\$(Platform)\\$(Configuration)\\'
 guid=root.find('.//m:ProjectGuid',N).text
 targets={x.text for x in root.findall('.//m:TargetName',N)}
 if not targets:targets={name}
 selected.append({'path':path,'root':root,'guid':guid,'name':name,'targets':targets,'variants':variants})

# L4D2 GameUI is intentionally a native x64-only VPC project. Keep its
# architecture-specific project file intact instead of synthesizing Win32
# configurations from the x64 VPC output.
gameui_path=ROOT/'gameui/gameui_terror_win64.vcxproj'
if gameui_path.is_file():
 gameui_root=E.parse(gameui_path).getroot()
 gameui_configs=cfgs(gameui_root)
 if gameui_configs!={'Debug|x64','Release|x64'}:
  raise RuntimeError('L4D2 GameUI must remain x64-only: '+str(sorted(gameui_configs)))
 for node in gameui_root.findall('.//m:ClCompile',N):
  source=node.get('Include','')
  if source.lower().endswith('tier0\\memoverride.cpp'):
   replacement=source[:-len('memoverride.cpp')]+'memoverride_terror.cpp'
   if not (gameui_path.parent/replacement).is_file():raise RuntimeError('Missing Terror allocator: '+replacement)
   node.set('Include',replacement)
 gameui_guid=gameui_root.find('.//m:ProjectGuid',N).text
 selected.append({'path':gameui_path,'root':gameui_root,'guid':gameui_guid,'name':'gameui','targets':{'gameui'},'variants':[gameui_path],'configurations':['Debug|x64','Release|x64']})

libraries={target.lower()+'.lib':p for p in selected for target in p['targets']}
for p in selected:
 root=p['root'];deps={}
 for group in list(root):
  if group.get('Label')=='TerrorNativeDependencies':root.remove(group)
 for group in root.findall('m:ItemGroup',N):
  for ref in list(group):
   if tag(ref)=='ProjectReference':group.remove(ref)
 for node in root.findall('.//m:Library',N):
  name=node.get('Include','').replace('\\','/').rsplit('/',1)[-1].lower()
  if name in libraries and libraries[name] is not p:
   node.set('Include','$(TerrorSourceRoot)runtime\\lib\\$(Platform)\\$(Configuration)\\'+name);deps[name]=libraries[name]
 for node in root.findall('.//m:AdditionalDependencies',N):
  if not node.text:continue
  parts=node.text.split(';')
  for i,part in enumerate(parts):
   name=part.replace('\\','/').rsplit('/',1)[-1].lower()
   if name in libraries and libraries[name] is not p:
    parts[i]='$(TerrorSourceRoot)runtime\\lib\\$(Platform)\\$(Configuration)\\'+name;deps[name]=libraries[name]
  node.text=';'.join(parts)
 if p['name'] in ('client','server','engine'):
  if 'libprotobuf.lib' not in libraries:raise RuntimeError('TERROR client/server/engine require the native libprotobuf_terror project.')
  for group in root.findall('m:ItemGroup',N):
   for item in list(group):
    if tag(item)=='Library' and item.get('Include','').replace('\\','/').rsplit('/',1)[-1].lower()=='libprotobuf.lib':group.remove(item)
  group=E.SubElement(root,Q('ItemGroup'))
  for platform in ARCHES:
   E.SubElement(group,Q('Library'),{'Include':'$(TerrorSourceRoot)runtime\\lib\\'+platform+'\\$(Configuration)\\libprotobuf.lib','Condition':"'$(Platform)'=='"+platform+"'"})
  deps['libprotobuf.lib']=libraries['libprotobuf.lib']
 dynamic=any(x.text in ('DynamicLibrary','Application') for x in root.findall('.//m:ConfigurationType',N))
 if p['name'] in ('client','server'):
  deps['matchmaking.lib']=libraries['matchmaking.lib'];deps['cryptlib.lib']=libraries['cryptlib.lib']
 p['deps']=list({v['guid']:v for v in deps.values()}.values())
 if p['deps']:
  group=E.SubElement(root,Q('ItemGroup'),{'Label':'TerrorNativeDependencies'})
  for dep in p['deps']:
   ref=E.SubElement(group,Q('ProjectReference'),{'Include':os.path.relpath(dep['path'],p['path'].parent).replace('/','\\')})
   E.SubElement(ref,Q('Project')).text=dep['guid']
   E.SubElement(ref,Q('ReferenceOutputAssembly')).text='false'
   E.SubElement(ref,Q('LinkLibraryDependencies')).text='false'
 for node in root.findall('.//m:Link/m:ProgramDatabaseFile',N):
  if node.text and '$(TerrorPdbSuffix)' not in node.text:node.text=node.text.removesuffix('.pdb')+'$(TerrorPdbSuffix).pdb'
 # Use the host-native protobuf 2.5.0 compiler, preserving the original legacy tool.
 for command in root.findall('.//m:CustomBuild/m:Command',N):
  if command.text:command.text=command.text.replace('protoc.exe','protoc_terror.exe')
 # Use the bundled converter for script headers emitted by the old VPCs.
 for item in root.findall('.//m:CustomBuild', N):
  if not item.get('Include', '').lower().endswith('.nut'):
   continue
  for command in item.findall('m:Command', N):
   command.text = 'powershell.exe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$(TerrorSourceRoot)porting/tools/texttoarray.ps1" "%(FullPath)" g_Script_%(Filename) "$(IntDir)%(Filename)_nut.h"'
   condition = command.get('Condition')
   inputs = next((x for x in item.findall('m:AdditionalInputs', N) if x.get('Condition') == condition), None)
   if inputs is None:
    inputs = E.SubElement(item, Q('AdditionalInputs'), {'Condition': condition} if condition else {})
   inputs.text = '$(TerrorSourceRoot)porting/tools/texttoarray.ps1;%(AdditionalInputs)'
 # Platform-specific CRT time and Steam imports must follow the selected target.
 parents={child:parent for parent in root.iter() for child in parent}
 for node in root.findall('.//m:PreprocessorDefinitions',N):
  owner=node;conditions=[]
  while owner is not None:
   conditions.append(owner.get('Condition',''));owner=parents.get(owner)
  if any('x64' in c and 'Win32' not in c for c in conditions) and node.text:
   node.text=';'.join(d for d in node.text.split(';') if d!='_USE_32BIT_TIME_T')
 steam_items=[x for x in root.findall('.//m:Library',N) if x.get('Include','').replace('\\','/').rsplit('/',1)[-1].lower() in ('steam_api.lib','steam_api64.lib')]
 if steam_items:
  for node in steam_items:parents[node].remove(node)
  group=E.SubElement(root,Q('ItemGroup'))
  for platform,lib in [('Win32','steam_api.lib'),('x64','x64/steam_api64.lib')]:
   E.SubElement(group,Q('Library'),{'Include':'$(TerrorSourceRoot)runtime/lib/'+lib,'Condition':"'$(Platform)'=='"+platform+"'"})
 # Scaleform changes IMatRenderContext's vtable. Every Terror target must agree.
 for definition in root.findall('.//m:PreprocessorDefinitions',N):
  if definition.text:definition.text=';'.join(part for part in definition.text.split(';') if part.split('=',1)[0].strip()!='INCLUDE_SCALEFORM')
 # Emit PROJECTDIR as a valid string token for both CL and IntelliSense.
 for definition in root.findall('.//m:PreprocessorDefinitions',N):
  if definition.text:definition.text=';'.join(('PROJECTDIR="'+p['path'].parent.as_posix()+'"') if part.startswith('PROJECTDIR=') else part for part in definition.text.split(';'))
 if p['name'] in ('client','server'):
  activity_file = (p['path'].parent.parent / 'shared/terror/TerrorViewModelActivities.inc').resolve()
  activity_items = []
  for group in root.findall('m:ItemGroup', N):
   for item in group:
    if tag(item) not in ('None', 'ClInclude'):
     continue
    include = item.get('Include', '')
    if not include.lower().endswith('terrorviewmodelactivities.inc'):
     continue
    if (p['path'].parent / include).resolve() == activity_file:
     activity_items.append((group, item))
  if not activity_file.is_file():
   for group, item in activity_items:
    group.remove(item)
  elif activity_items:
   # Reuse the VPC item and its filter instead of adding a second item type.
   preferred = next((item for _, item in activity_items if tag(item) == 'None'), activity_items[0][1])
   preferred.attrib.pop('Condition', None)
   for group, item in activity_items:
    if item is not preferred:
     group.remove(item)
  else:
   include = os.path.relpath(activity_file, p['path'].parent)
   E.SubElement(E.SubElement(root, Q('ItemGroup')), Q('ClInclude'), {'Include': include})
 if p['name']=='server':
  if not any(x.get('Include','').replace('\\','/').lower()=='func_elevator.cpp' for x in root.findall('.//m:ClCompile',N)):
   E.SubElement(E.SubElement(root,Q('ItemGroup')),Q('ClCompile'),{'Include':'func_elevator.cpp'})
 if p['name']=='client':
  if not any(x.get('Include','').replace('\\','/').lower()=='c_func_elevator.cpp' for x in root.findall('.//m:ClCompile',N)):
   E.SubElement(E.SubElement(root,Q('ItemGroup')),Q('ClCompile'),{'Include':'c_func_elevator.cpp'})
  # Retain optional TERROR/CSGO add-ons only when their source files are present.
  # A retail L4D2 source-tree replacement intentionally omits these later add-ons.
  optional_client_files=[
   ('ClCompile','terror/gameui/mod/vfilters.cpp'),
   ('ClInclude','terror/gameui/mod/vfilters.h'),
   ('ClInclude','terror/TerrorVisualFilters.h'),
   ('ClCompile','terror/TerrorVisualFilters.cpp'),
   ('ClCompile','terror/gameui/mod/terror_dedicated_search.cpp'),
   ('ClCompile','terror/gameui/video_services/ffmpeg_video_services.cpp'),
  ]
  for item_kind,item_path in optional_client_files:
   item_key=item_path.replace('\\','/').lower()
   source_path=p['path'].parent/item_path
   existing=[x for x in root.findall('.//m:'+item_kind,N) if x.get('Include','').replace('\\','/').lower()==item_key]
   if not source_path.is_file():
    for group in root.findall('m:ItemGroup',N):
     for item in list(group):
      if tag(item)==item_kind and item.get('Include','').replace('\\','/').lower()==item_key:
       group.remove(item)
   elif not existing:
    E.SubElement(E.SubElement(root,Q('ItemGroup')),Q(item_kind),{'Include':item_path})
  ffmpeg_source=p['path'].parent/'terror/gameui/video_services/ffmpeg_video_services.cpp'
  if ffmpeg_source.is_file():
   for group in root.findall('m:ItemDefinitionGroup',N):
    compiler=group.find('m:ClCompile',N)
    if compiler is not None:
     include=compiler.find('m:AdditionalIncludeDirectories',N)
     if include is not None and 'thirdparty/ffmpeg/include' not in (include.text or ''):include.text='$(TerrorSourceRoot)thirdparty/ffmpeg/include;$(ProjectDir)terror/gameui/video_services;'+(include.text or '')
    linker=group.find('m:Link',N)
    if linker is not None:
     deps=linker.find('m:AdditionalDependencies',N)
     if deps is not None and 'ffmpeg/lib/avformat.lib' not in (deps.text or ''):deps.text=';'.join('$(TerrorSourceRoot)thirdparty/ffmpeg/lib/'+lib+'.lib' for lib in ['avcodec','avformat','avutil','swscale'])+';'+(deps.text or '')
  else:
   for group in root.findall('m:ItemDefinitionGroup',N):
    compiler=group.find('m:ClCompile',N)
    if compiler is not None:
     include=compiler.find('m:AdditionalIncludeDirectories',N)
     if include is not None and include.text:
      include.text=';'.join(part for part in include.text.split(';') if 'thirdparty/ffmpeg/include' not in part.lower() and 'terror/gameui/video_services' not in part.lower())
    linker=group.find('m:Link',N)
    if linker is not None:
     deps=linker.find('m:AdditionalDependencies',N)
     if deps is not None and deps.text:
      deps.text=';'.join(part for part in deps.text.split(';') if 'thirdparty/ffmpeg/lib/' not in part.lower())
 if p['name']=='stdshader_dx9':
  for source in ['infected.cpp','infected_dx9_helper.cpp']:
   if not any(x.get('Include','')==source for x in root.findall('.//m:ClCompile',N)):
    E.SubElement(E.SubElement(root,Q('ItemGroup')),Q('ClCompile'),{'Include':source})
  if not any(x.get('Include','')=='TerrorSkyLDR.cpp' for x in root.findall('.//m:ClCompile',N)):
   E.SubElement(E.SubElement(root,Q('ItemGroup')),Q('ClCompile'),{'Include':'TerrorSkyLDR.cpp'})
  for source in ['terror_vertexlit_and_unlit_generic_vs20.fxc','terror_vertexlit_and_unlit_generic_ps2x.fxc']:
   if not any(x.get('Include','')==source for x in root.findall('.//m:None',N)):
    E.SubElement(E.SubElement(root,Q('ItemGroup')),Q('None'),{'Include':source})
 if p['name']=='shaderapidx9':
  for node in root.findall('.//m:AdditionalDependencies',N):
   if node.text:node.text=node.text.replace('$(TerrorSourceRoot)thirdparty/nvidia/nvapi/lib/nvapi.lib','$(TerrorSourceRoot)runtime/lib/Win32/sdk/nvapi.lib')
  for group in root.findall('m:ItemDefinitionGroup/m:ClCompile',N):
   definitions=group.find('m:PreprocessorDefinitions',N)
   if definitions is not None and 'DYNAMIC_SHADER_COMPILE' not in (definitions.text or '').split(';'):definitions.text='DYNAMIC_SHADER_COMPILE;'+(definitions.text or '')
 is_static=any(node.text=='StaticLibrary' for node in root.findall('.//m:ConfigurationType',N))
 if is_static:
  for node in root.findall('.//m:ProgramDataBaseFileName',N):node.text='$(OutDir)$(TargetName).pdb'
  for group in root.findall('m:ItemDefinitionGroup/m:ClCompile',N):
   for key,value in [('ProgramDataBaseFileName','$(OutDir)$(TargetName).pdb'),('ForceSynchronousPDBWrites','true')]:
    node=group.find('m:'+key,N)
    if node is None:node=E.SubElement(group,Q(key))
    node.text=value
 if p['name']=='engine':
  for group in root.findall('m:ItemGroup',N):
   for item in list(group):
    if tag(item)=='Library' and 'phonon3d' in item.get('Include','').lower():group.remove(item)
  group=E.SubElement(root,Q('ItemGroup'),{'Condition':"'$(TerrorUseSteamAudio)'=='true'"})
  for platform,arch in [('Win32','win32'),('x64','x64')]:
   E.SubElement(group,Q('Library'),{'Include':'$(TerrorSourceRoot)lib/common/'+arch+'/phonon3d.lib','Condition':"'$(Platform)'=='"+platform+"'"})
  group=E.SubElement(root,Q('ItemDefinitionGroup'),{'Condition':"'$(TerrorUseSteamAudio)'=='true'"})
  E.SubElement(E.SubElement(group,Q('ClCompile')),Q('PreprocessorDefinitions')).text='TERROR_USE_STEAM_AUDIO;%(PreprocessorDefinitions)'
 if p['name']=='engine':
  for group in list(root):
   if group.get('Label')=='TerrorSteamDatagram':root.remove(group)
  for group in root.findall('m:ItemGroup',N):
   for item in list(group):
    if tag(item)=='Library' and 'steamdatagramlib' in item.get('Include','').lower():group.remove(item)
  group=E.SubElement(root,Q('ItemGroup'),{'Condition':"'$(TerrorUseSteamDatagram)'=='true'",'Label':'TerrorSteamDatagram'})
  for platform,arch in [('Win32',''),('x64','x64/')]:
   E.SubElement(group,Q('Library'),{'Include':'$(TerrorSourceRoot)lib/public/'+arch+'2015/steamdatagramlib.lib','Condition':"'$(Platform)'=='"+platform+"'"})
  group=E.SubElement(root,Q('ItemDefinitionGroup'),{'Condition':"'$(TerrorUseSteamDatagram)'=='true'",'Label':'TerrorSteamDatagram'})
  E.SubElement(E.SubElement(group,Q('ClCompile')),Q('PreprocessorDefinitions')).text='TERROR_USE_STEAM_DATAGRAM;%(PreprocessorDefinitions)'
 # A configuration-dependent library path needs one VS project item. The old
 # protobuf/Debug variants now resolve through $(Configuration), not exclusions.
 seen_libraries=set()
 for group in root.findall('m:ItemGroup',N):
  for item in list(group):
   if tag(item)!='Library':continue
   inc=item.get('Include','')
   if inc.startswith('$(TerrorSourceRoot)runtime\\lib\\$(Platform)\\$(Configuration)\\'):
    item.attrib.pop('Condition',None)
    for child in list(item):
     if tag(child)=='ExcludedFromBuild':item.remove(child)
   key=(os.path.normcase(os.path.normpath(inc)),group.get('Condition',''),item.get('Condition',''),tuple(signature(child) for child in item))
   if key in seen_libraries:
    group.remove(item)
   else:seen_libraries.add(key)
 # Keep source lists unique after platform-dependent library path normalization.
 for platform in ARCHES:
  assert {c+'|'+platform for c in CONFIGS} <= cfgs(root)
 save(p['path'],root)

# Remove the recursive PreLink build: normal references make VS schedule Crypto++ exactly once.
targets_path=ROOT/'Directory.Build.targets';backup(targets_path)
t=E.parse(targets_path);r=t.getroot()
for x in list(r):
 if x.get('Name')=='BuildTerrorCryptoDependency':r.remove(x)
for x in r.iter('AdditionalDependencies'):
 if x.text and 'matchmaking.lib' in x.text:x.text='$(TerrorSourceRoot)runtime\\lib\\$(Platform)\\$(Configuration)\\matchmaking.lib;%(AdditionalDependencies)'
for x in r.iter('ImportLibrary'):
 if x.text and 'matchmaking.lib' in x.text:x.text='$(TerrorSourceRoot)runtime\\lib\\$(Platform)\\$(Configuration)\\matchmaking.lib'
# Native game ABI disables checked STL iterators in Debug too.
for previous in list(r):
 if previous.get('Label')=='TerrorNativeIteratorABI':r.remove(previous)
group=E.SubElement(r,'ItemDefinitionGroup',{'Label':'TerrorNativeIteratorABI','Condition':"$([System.String]::Copy('$(MSBuildProjectName)').Contains('_terror'))"})
E.SubElement(E.SubElement(group,'ClCompile'),'PreprocessorDefinitions').text='_ITERATOR_DEBUG_LEVEL=0;_HAS_ITERATOR_DEBUGGING=0;%(PreprocessorDefinitions)'
for previous in list(r):
 if previous.get('Label')=='TerrorNoScaleform':r.remove(previous)
group=E.SubElement(r,'ItemDefinitionGroup',{'Label':'TerrorNoScaleform','Condition':"$([System.String]::Copy('$(MSBuildProjectName)').Contains('_terror'))"})
E.SubElement(E.SubElement(group,'ClCompile'),'UndefinePreprocessorDefinitions').text='INCLUDE_SCALEFORM;%(UndefinePreprocessorDefinitions)'
E.indent(r,space=' ');write_if_changed(targets_path,E.tostring(r,encoding='utf-8',xml_declaration=True))

# Check for accidental dependency cycles before publishing a solution.
visited=set();visiting=set()
def visit(p):
 if p['guid'] in visiting:raise RuntimeError('Dependency cycle: '+p['name'])
 if p['guid'] in visited:return
 visiting.add(p['guid'])
 for d in p['deps']:visit(d)
 visiting.remove(p['guid']);visited.add(p['guid'])
for p in selected:visit(p)
folder_names=['Juego','Motor','Bibliotecas','Dependencias externas']
folder_guids={s:'{'+str(uuid.uuid5(uuid.NAMESPACE_URL,'everything-terror/VS2022/'+s)).upper()+'}' for s in folder_names}
def folder(p):
 if p['name'] in ('client','server','matchmaking','launcher','launcher_main','gameui'):return 'Juego'
 if p['name'] in ('engine','filesystem_stdio','inputsystem','tier0','vstdlib'):return 'Motor'
 if p['path'].relative_to(ROOT).parts[0] in ('external','thirdparty'):return 'Dependencias externas'
 return 'Bibliotecas'
lines=['Microsoft Visual Studio Solution File, Format Version 12.00','# Visual Studio Version 17','VisualStudioVersion = 17.0.31903.59','MinimumVisualStudioVersion = 10.0.40219.1']
for s,g in folder_guids.items():lines+=['Project("{2150E333-8FDC-42A3-9474-1A3956D46DE8}") = "'+s+'", "'+s+'", "'+g+'"','EndProject']
# Put the game executable first inside its folder.
selected.sort(key=lambda p:(p['name']!='launcher_main',folder(p),p['name']))
for p in selected:
 rel=str(p['path'].relative_to(ROOT)).replace('/','\\')
 lines+=['Project("{BC8A1FFA-BEE3-4634-8014-F334798102B3}") = "'+p['name']+' (Terror)", "'+rel+'", "'+p['guid']+'"','EndProject']
lines+=['Global','\tGlobalSection(SolutionConfigurationPlatforms) = preSolution']
for c in CONFIGS:
 for a in ARCHES:lines+=['\t\t'+c+'|'+a+' = '+c+'|'+a]
lines+=['\tEndGlobalSection','\tGlobalSection(ProjectConfigurationPlatforms) = postSolution']
for p in selected:
 for config in p.get('configurations',[c+'|'+a for c in CONFIGS for a in ARCHES]):
  for suffix in ('ActiveCfg','Build.0'):lines+=['\t\t'+p['guid']+'.'+config+'.'+suffix+' = '+config]
lines+=['\tEndGlobalSection','\tGlobalSection(NestedProjects) = preSolution']
for p in selected:lines+=['\t\t'+p['guid']+' = '+folder_guids[folder(p)]]
lines+=['\tEndGlobalSection','\tGlobalSection(SolutionProperties) = preSolution','\t\tHideSolutionNode = FALSE','\tEndGlobalSection','EndGlobal']
(ROOT/'everything-terror.sln').write_text('\n'.join(lines)+'\n',encoding='utf-8-sig')
report={'solution':'everything-terror.sln','configurations':[c+'|'+a for c in CONFIGS for a in ARCHES],'projects':[{'path':p['path'].relative_to(ROOT).as_posix(),'guid':p['guid'],'folder':folder(p),'dependencies':[d['path'].relative_to(ROOT).as_posix() for d in p['deps']],**({'configurations':p['configurations']} if 'configurations' in p else {})} for p in selected]}
(ROOT/'porting/everything_terror_projects.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
if '--archive' in sys.argv:
 keep={p['path'].resolve() for p in selected}
 candidates=list(ROOT.glob('*.sln'))
 candidates += [p for p in ROOT.rglob('*.vcxproj') if not {'porting','runtime'} & set(p.relative_to(ROOT).parts) and p.resolve() not in keep]
 archived=[]
 for p in candidates:
  if p.name=='everything-terror.sln':continue
  # Check both resolved paths stay inside the exact requested source tree.
  p.resolve().relative_to(ROOT.resolve())
  for candidate in [p]+[Path(str(p)+s) for s in ('.filters','.user') if Path(str(p)+s).exists()]:
   target=(ARCHIVE/candidate.relative_to(ROOT)).resolve();target.relative_to(ARCHIVE.resolve())
   backup(candidate);candidate.unlink();archived.append(candidate.relative_to(ROOT).as_posix())
 (ARCHIVE/'archived_files.json').write_text(json.dumps(archived,indent=2),encoding='utf-8')
 print('Archived',len(archived),'old build metadata files; source code and binaries retained.')
# Keep VS Local Windows Debugger pointed at the deployed game, including DLL projects.
for project in selected:
 user_path=Path(str(project['path'])+'.user')
 user_root=E.parse(user_path).getroot() if user_path.exists() else E.Element(Q('Project'),{'ToolsVersion':'Current'})
 for config in project.get('configurations',[c+'|'+a for c in CONFIGS for a in ARCHES]):
  configuration,arch=config.split('|',1)
  condition="'$(Configuration)|$(Platform)'=='"+configuration+'|'+arch+"'"
  group=next((g for g in user_root.findall('m:PropertyGroup',N) if g.get('Condition')==condition),None)
  if group is None:group=E.SubElement(user_root,Q('PropertyGroup'),{'Condition':condition})
  game_root=ROOT.parent/'game'
  values={'LocalDebuggerCommand':str(game_root/('left4dead3.exe' if arch=='x64' else 'left4dead3_x86.exe')),
          'LocalDebuggerWorkingDirectory':str(game_root),
          'LocalDebuggerCommandArguments':'-game "'+str(game_root/'left4dead3')+'" -dev -console -novid',
          'DebuggerFlavor':'WindowsLocalDebugger'}
  for key,value in values.items():
   node=group.find('m:'+key,N)
   if node is None:node=E.SubElement(group,Q(key))
   node.text=value
 save(user_path,user_root)
print('Created everything-terror.sln:',len(selected),'projects, Debug/Release x Win32/x64.')
