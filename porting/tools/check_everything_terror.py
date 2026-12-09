from pathlib import Path
import concurrent.futures, json, subprocess, xml.etree.ElementTree as E
R=Path(__file__).resolve().parents[2]
M=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe')
report=json.loads((R/'porting/everything_terror_projects.json').read_text())
props='Configuration,Platform,PlatformToolset,WindowsTargetPlatformVersion,TargetName,TargetPath,OutDir,IntDir,TerrorGameRoot'
def check(args):
 p,c,a=args
 cmd=[str(M),str(R/p['path']),'/nologo','/nr:false','/p:Configuration='+c,'/p:Platform='+a,'/getProperty:'+props,'/getItem:ProjectReference,Library,ClCompile']
 res=subprocess.run(cmd,cwd=R,capture_output=True,text=True,encoding='utf-8',errors='replace',creationflags=subprocess.CREATE_NO_WINDOW)
 row={'project':p['path'],'configuration':c+'|'+a,'exit_code':res.returncode,'errors':[]}
 try:
  data=json.loads(res.stdout);row['properties']=data['Properties'];items=data['Items']
  d=data['Properties']
  for k,v in [('Configuration',c),('Platform',a),('PlatformToolset','v143'),('WindowsTargetPlatformVersion','10.0.26100.0')]:
   if d.get(k)!=v:row['errors'].append(k+': '+str(d.get(k)))
  if '\\'+a+'\\'+c+'\\' not in d['IntDir']:row['errors'].append('Intermediate directory is not isolated')
  seen=set();duplicate=[]
  for src in items.get('ClCompile',[]):
   key=src.get('FullPath',src['Identity']).lower()
   if key in seen:duplicate.append(key)
   seen.add(key)
   defs=src.get('PreprocessorDefinitions','').split(';')
   if a=='Win32' and any(x in defs for x in ['_WIN64','WIN64','PLATFORM_64BITS','COMPILER_MSVC64']):row['errors'].append('x64 compiler defines active in Win32: '+src['Identity']);break
   if a=='x64' and '_USE_32BIT_TIME_T' in defs:row['errors'].append('32-bit time forced in x64: '+src['Identity']);break
   if a=='x64' and 'COMPILER_MSVC32' in defs:row['errors'].append('Win32 compiler define active in x64: '+src['Identity']);break
  library_paths=set()
  for library in items.get('Library',[]):
   key=library.get('FullPath',library['Identity']).lower()
   if key in library_paths:row['errors'].append('Duplicate library: '+key)
   library_paths.add(key)
   if 'steam_api' in key and ('steam_api64.lib' in key)!=(a=='x64'):row['errors'].append('Steam library architecture mismatch: '+key)
  # A successful evaluation can still omit required native link inputs.
  library_names={Path(x['Identity'].replace('\\','/')).name.lower() for x in items.get('Library',[])}
  project_name=Path(p['path']).stem
  if project_name=='engine_terror':
   for required in ('dsound.lib','dxguid.lib'):
    if required not in library_names:row['errors'].append('Missing engine Windows SDK library: '+required)
  if project_name=='server_terror':
   references={Path(x['Identity'].replace('\\','/')).name.lower() for x in items.get('ProjectReference',[])}
   for required in ('particles_server','responselib'):
    if required+'.lib' not in library_names:row['errors'].append('Missing server native library: '+required)
    if required+'_terror.vcxproj' not in references:row['errors'].append('Missing server native project reference: '+required)
  if project_name in ('client_terror','server_terror'):
   if not any(x['Identity'].replace('\\','/').lower().endswith('/terror_usermessages.pb.cc') for x in items.get('ClCompile',[])):row['errors'].append('Missing native Terror user-message protobuf source')
  if project_name=='vscript_terror':
   for src in items.get('ClCompile',[]):
    if Path(src['Identity'].replace('\\','/')).name.lower() in ('vsquirrel.cpp','vlua.cpp','vscript.cpp') and 'TERROR' not in src.get('PreprocessorDefinitions','').split(';'):row['errors'].append('VScript ABI missing TERROR: '+src['Identity'])
  if project_name=='particles_server_terror':
   for src in items.get('ClCompile',[]):
    defs=src.get('PreprocessorDefinitions','').split(';')
    if 'particles\\' in src['Identity'].lower().replace('/','\\') and 'SERVER_PARTICLE_LIB=1' not in defs:row['errors'].append('Missing SERVER_PARTICLE_LIB=1: '+src['Identity'])
  row['compile_inputs']=len(seen)
  if duplicate:row['errors'].append('Duplicate compile inputs: '+str(duplicate))
  row['references']=[x['Identity'] for x in items.get('ProjectReference',[])]
  for ref in items.get('ProjectReference',[]):
   if not Path(ref['FullPath']).is_file():row['errors'].append('Missing project reference: '+ref['Identity'])
 except Exception as exc:row['errors'].append(str(exc));row['output']=(res.stdout+'\n'+res.stderr)[-5000:]
 return row
jobs=[(p,*configuration.split('|',1)) for p in report['projects'] for configuration in p.get('configurations',report['configurations'])]
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:rows=list(pool.map(check,jobs))
solutions=[]
for c in ['Debug','Release']:
 for a in ['Win32','x64']:
  result=subprocess.run([str(M),'everything-terror.sln','/nologo','/nr:false','/t:ValidateSolutionConfiguration','/p:Configuration='+c,'/p:Platform='+a],cwd=R,capture_output=True,text=True,encoding='utf-8',errors='replace',creationflags=subprocess.CREATE_NO_WINDOW)
  solutions.append({'configuration':c+'|'+a,'exit_code':result.returncode,'output':result.stdout+result.stderr})
fail=[r for r in rows if r['exit_code'] or r['errors']]
output={'projects':len(report['projects']),'evaluations':len(rows),'failed':len(fail),'rows':rows,'solutions':solutions}
(R/'porting/logs/check_everything_terror_configurations.json').write_text(json.dumps(output,indent=2),encoding='utf-8')
print('Evaluated',len(rows),'project configurations;',len(fail),'failed')
for r in fail:print(r['project'],r['configuration'],r['errors'],r.get('output','')[-500:])
for s in solutions:print('Solution',s['configuration'],'exit',s['exit_code'])
raise SystemExit(bool(fail or any(s['exit_code'] for s in solutions)))
