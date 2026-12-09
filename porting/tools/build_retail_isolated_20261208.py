import pathlib,datetime,subprocess,json,os,hashlib
root=pathlib.Path.cwd()
b=root/'porting/backups'/('retail_full_isolated_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
b.mkdir(parents=True)
print('BUILD DIR',b,flush=True)
def snapshot():
 out={}
 for base in ('game','public','common','utils/common'):
  for p in (root/base).rglob('*'):
   if p.suffix.lower() not in ('.h','.hpp','.inl','.cpp','.cc','.c','.inc','.vcxproj','.props','.targets'):continue
   if any(x.lower() in ('build_terror','debug','release','.vs') for x in p.relative_to(root).parts):continue
   try:out[str(p.relative_to(root))]=hashlib.sha256(p.read_bytes()).hexdigest()
   except OSError: pass
 for p in [root/'Directory.Build.props',root/'Directory.Build.targets']:
  out[p.name]=hashlib.sha256(p.read_bytes()).hexdigest()
 return out
before=snapshot()
(b/'source_before.json').write_text(json.dumps(before))
msbuild=pathlib.Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\amd64\MSBuild.exe')
assert msbuild.is_file()
env=os.environ.copy();env['_CL_']='/MP2'
results=[]
for side in ('server','client'):
 obj=b/'obj'/side;out=b/'staged'/side
 obj.mkdir(parents=True);out.mkdir(parents=True)
 project=root/'game'/side/(side+'_terror.vcxproj')
 cmd=[str(msbuild),str(project),'/t:Build','/p:Configuration=Release','/p:Platform=x64','/p:TerrorNoDeploy=true','/p:TerrorSkipProtocolGeneration=true','/p:BuildProjectReferences=false','/p:PostBuildEventUseInBuild=false','/p:IntDir='+obj.as_posix()+'/','/p:OutDir='+out.as_posix()+'/','/m:1','/nr:false','/nologo','/v:minimal']
 (b/(side+'_command.json')).write_text(json.dumps(cmd))
 print('START',side,flush=True)
 with (b/(side+'.log')).open('wb') as f:
  p=subprocess.Popen(cmd,cwd=root,env=env,stdout=f,stderr=subprocess.STDOUT)
  print('MSBUILD PID',p.pid,flush=True)
  code=p.wait()
 dll=out/(side+'.dll')
 result={'side':side,'exit':code,'dll_exists':dll.exists()}
 if dll.exists():result['sha256']=hashlib.sha256(dll.read_bytes()).hexdigest()
 results.append(result);print(result,flush=True)
 (b/'build_results.json').write_text(json.dumps(results,indent=2))
 if code!=0:break
after=snapshot()
diff=sorted(k for k in before.keys()|after.keys() if before.get(k)!=after.get(k))
(b/'source_changes_during_build.json').write_text(json.dumps(diff,indent=2))
print('SOURCE DIFF COUNT',len(diff),flush=True)
raise SystemExit(0 if len(results)==2 and not diff and all(x['exit']==0 and x['dll_exists'] for x in results) else 1)
