from pathlib import Path
import re, json, xml.etree.ElementTree as ET, hashlib, shutil, csv, uuid
N=Path(r'C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch')
O=Path(r'C:\Users\jeffe\Downloads\l4d3-peru\source-sdk-2013-master\src')
BASE=N.parent/'cstrike15_src-master'
def put(rel,text):
 p=N/rel;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(text,encoding='utf-8')

# Keep the migration tools with the project they prepare, away from old sources.
for p in (O/'tmp').glob('*csgo*.py'):
 dst=N/'porting/tools'/p.name;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(p,dst)

# A narrowly scoped modern-build overlay. Original CSGO projects are unaffected.
put('Directory.Build.props', '''<Project>
 <PropertyGroup Condition="$([System.String]::Copy('$(MSBuildProjectName)').EndsWith('_terror'))">
  <PlatformToolset>v143</PlatformToolset>
  <WindowsTargetPlatformVersion>10.0</WindowsTargetPlatformVersion>
 </PropertyGroup>
</Project>
''')
put('Directory.Build.targets', '''<Project>
 <PropertyGroup Condition="$([System.String]::Copy('$(MSBuildProjectName)').EndsWith('_terror'))">
  <PlatformToolset>v143</PlatformToolset>
  <WindowsTargetPlatformVersion>10.0</WindowsTargetPlatformVersion>
 </PropertyGroup>
</Project>
''')

# Verified name changes: preserve behavior, don't mask missing engine features.
p=N/'matchmaking/terror/mm_loading_metadata.h';t=p.read_text();t=t.replace('V_strchr(', 'strchr(')
if '#include <string.h>' not in t:t='#include <string.h>\n'+t
p.write_text(t)
p=N/'matchmaking/terror/mm_framework.cpp';t=p.read_text()
t=t.replace('FCVAR_ARCHIVE | FCVAR_ARCHIVE_XBOX','FCVAR_ARCHIVE')
# The old public enum used aliases that the native CSGO interface does not have.
# Positional initializers also differ, so leave the title-data adaptation flagged.
p.write_text(t)

# VPC writes valid project XML, but its supplied 2017 binary crashes during
# finalization for these manifests. Keep a reproducible solution-assembly step,
# validating source XML rather than pretending generation returned success.
tool=r'''from pathlib import Path
import xml.etree.ElementTree as ET, json, re
ROOT=Path(__file__).resolve().parents[2]
NS={'m':'http://schemas.microsoft.com/developer/msbuild/2003'}
projects=[('Launcher Main (Terror)','launcher_main/launcher_main_terror.vcxproj'),
 ('Launcher (Terror)','launcher/launcher_terror.vcxproj'),
 ('Matchmaking (Terror)','matchmaking/matchmaking_terror.vcxproj'),
 ('Client (Terror)','game/client/client_terror.vcxproj'),
 ('Server (Terror)','game/server/server_terror.vcxproj')]
items=[]; audit=[]
for label,rel in projects:
 p=ROOT/rel
 tree=ET.parse(p)
 guid=tree.find('.//m:ProjectGuid',NS).text
 # Normalize a macro expanded incorrectly by the legacy server manifest before
 # it was corrected. This substitution is deterministic and project-specific.
 text=p.read_text(encoding='utf-8-sig').replace('$SRVSRCDIR','.')
 # Allocator compatibility remains isolated from CSGO's original targets.
 if 'launcher_main' not in rel:
  text=text.replace('tier0\\memoverride.cpp','tier0\\memoverride_terror.cpp')
  text=text.replace('tier0/memoverride.cpp','tier0/memoverride_terror.cpp')
 p.write_text(text,encoding='utf-8')
 tree=ET.parse(p)
 missing=[]
 for node in tree.findall('.//m:ClCompile',NS):
  value=node.get('Include')
  if not value or '$(' in value:continue
  if not (p.parent/value.replace('\\','/')).is_file():missing.append(value)
 audit.append({'project':rel,'missing_compile_inputs':missing})
 items.append((label,rel,guid))
lines=['Microsoft Visual Studio Solution File, Format Version 12.00',
 '# Visual Studio Version 17','VisualStudioVersion = 17.0.31903.59',
 'MinimumVisualStudioVersion = 10.0.40219.1']
mm=next(g for _,r,g in items if r.startswith('matchmaking/'))
for label,rel,guid in items:
 lines.append('Project("{BC8A1FFA-BEE3-4634-8014-F334798102B3}") = "'+label+'", "'+rel.replace('/','\\')+'", "'+guid+'"')
 if rel.startswith('game/'):
  lines+=['\tProjectSection(ProjectDependencies) = postProject','\t\t'+mm+' = '+mm,'\tEndProjectSection']
 lines.append('EndProject')
lines+=['Global','\tGlobalSection(SolutionConfigurationPlatforms) = preSolution',
 '\t\tDebug|Win32 = Debug|Win32','\t\tRelease|Win32 = Release|Win32','\tEndGlobalSection',
 '\tGlobalSection(ProjectConfigurationPlatforms) = postSolution']
for _,_,guid in items:
 for cfg in ['Debug','Release']:
  for suffix in ['ActiveCfg','Build.0']:
   lines.append('\t\t'+guid+'.'+cfg+'|Win32.'+suffix+' = '+cfg+'|Win32')
lines+=['\tEndGlobalSection','EndGlobal']
(ROOT/'l4d3_terror.sln').write_text('\n'.join(lines)+'\n',encoding='utf-8-sig')
(ROOT/'porting/project_inputs.json').write_text(json.dumps(audit,indent=2))
print('Assembled 5 valid XML projects; this does not imply successful compilation.')
for row in audit:print(row['project']+': '+str(len(row['missing_compile_inputs']))+' missing compile inputs')
'''
put('porting/tools/assemble_solution.py',tool)
put('CreateTerrorSolution.bat',r'''@echo off
setlocal
pushd "%~dp0"
if not exist porting\logs mkdir porting\logs
devtools\bin\vpc.exe /csgo /define:TERROR /fi +terror /mksln l4d3_terror.sln > porting\logs\generate_terror.log 2>&1
set "result=%errorlevel%"
type porting\logs\generate_terror.log
if not "%result%"=="0" (
 echo VPC failed with %result%. See porting/STATUS.md.
 echo Existing generated XML can be checked using porting/tools/assemble_solution.py.
)
popd
exit /b %result%
''')
put('BuildTerror.bat',r'''@echo off
setlocal
pushd "%~dp0"
set "buildTool=%ProgramFiles%\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe"
if not exist "%buildTool%" (
 echo Visual Studio 2022 Community MSBuild not found. Use your installed MSBuild.
 popd
 exit /b 1
)
"%buildTool%" l4d3_terror.sln /m:2 /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 /p:WindowsTargetPlatformVersion=10.0 /nologo /verbosity:minimal > porting\logs\build_terror.log 2>&1
set "result=%errorlevel%"
type porting\logs\build_terror.log
popd
exit /b %result%
''')

manifest=json.loads((N/'porting/import_manifest.json').read_text(encoding='utf-8'))
rows=sorted(set(manifest['referenced_common_conflicts']+manifest['terror_guarded_common_conflicts']))
with (N/'porting/common_adaptation.csv').open('w',newline='',encoding='utf-8-sig') as f:
 w=csv.writer(f);w.writerow(['file','legacy_snapshot','status'])
 for rel in rows:w.writerow([rel,'porting/legacy/'+rel,'pending deliberate merge into CSGO'])

# Verify that the independent CSGO game projects were not replaced.
protected=['game/client/client_cstrike15.vpc','game/server/server_cstrike15.vpc',
 'game/server/server_cstrike15_inc.vpc','launcher/launcher.cpp','launcher/launcher.vpc',
 'launcher_main/main.cpp','launcher_main/launcher_main.vpc','matchmaking/matchmaking_cstrike15.vpc',
 'vpc_scripts/projects.vgc','vpc_scripts/groups.vgc','public/tier0/memoverride.cpp']
integrity=[]
for rel in protected:
 ref=BASE/rel;now=N/rel
 integrity.append({'path':rel,'identical_to_supplied_csgo':ref.is_file() and now.is_file() and ref.read_bytes()==now.read_bytes()})
put('porting/csgo_integrity.json',json.dumps(integrity,indent=2))

# Runtime content inventory: do not unknowingly copy old CSS engine DLLs,
# caches, saves or shaders into a CSGO runtime.
runtime=O.parent/'game/left4dead3'
assets=[]
for name in ['cfg','missions','resource','scripts','materials','models','particles','maps','mapsrc','sound','scenes','media']:
 folder=runtime/name
 total=0;count=0
 if folder.exists():
  for p in folder.rglob('*'):
   if p.is_file():count+=1;total+=p.stat().st_size
 assets.append({'folder':str(folder),'files':count,'bytes':total,'status':'source content remains in old project; mount/conversion pending'})
put('porting/content_inventory.json',json.dumps(assets,indent=2))
print(json.dumps({'common_files_to_adapt':len(rows),'protected_csgo_files_unchanged':all(x['identical_to_supplied_csgo'] for x in integrity),'content_files':sum(x['files'] for x in assets)},indent=2))
