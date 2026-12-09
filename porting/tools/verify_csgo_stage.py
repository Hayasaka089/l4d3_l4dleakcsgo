from pathlib import Path
import subprocess,json,shutil,re,hashlib,xml.etree.ElementTree as ET
N=Path(r'C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch')
O=Path(r'C:\Users\jeffe\Downloads\l4d3-peru\source-sdk-2013-master\src')
def put(rel,text):
 p=N/rel;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(text,encoding='utf-8')
put('public/terror_compat/typeinfo.h','#pragma once\n#include <typeinfo>\n')
for rel in ['Directory.Build.props','Directory.Build.targets']:
 p=N/rel;t=p.read_text()
 t=t.replace('<ForcedIncludeFiles>', '<AdditionalIncludeDirectories>$(MSBuildThisFileDirectory)public/terror_compat;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>\n   <ForcedIncludeFiles>',1)
 p.write_text(t)
p=N/'Directory.Build.targets';t=p.read_text()
t=t.replace('</Project>',''' <ItemGroup Condition="$([System.String]::Copy('$(MSBuildProjectName)').EndsWith('_terror'))">
  <ClCompile Update="@(ClCompile)" Condition="'%(ClCompile.Filename)' == 'memoverride_terror'">
   <ForcedIncludeFiles></ForcedIncludeFiles>
  </ClCompile>
 </ItemGroup>
 <Target Name="GenerateTerrorProtocols" BeforeTargets="PrepareForBuild"
  Condition="'$(MSBuildProjectName)' == 'client_terror' Or '$(MSBuildProjectName)' == 'server_terror'">
  <MakeDir Directories="$(ProjectDir)generated_proto_terror" />
  <Exec Command="&quot;$(MSBuildThisFileDirectory)devtools/bin/protoc.exe&quot; &quot;--proto_path=$(MSBuildThisFileDirectory)common&quot; &quot;--proto_path=$(MSBuildThisFileDirectory)thirdparty/protobuf-2.5.0/src&quot; &quot;--cpp_out=$(ProjectDir)generated_proto_terror&quot; &quot;$(MSBuildThisFileDirectory)common/netmessages.proto&quot; &quot;$(MSBuildThisFileDirectory)common/network_connection.proto&quot;" />
 </Target>
</Project>''');p.write_text(t)
for side in ['client','server']:
 out=N/f'game/{side}/generated_proto_terror';out.mkdir(exist_ok=True)
 result=subprocess.run([str(N/'devtools/bin/protoc.exe'),'--proto_path='+str(N/'common'),
 '--proto_path='+str(N/'thirdparty/protobuf-2.5.0/src'),'--cpp_out='+str(out),
 str(N/'common/netmessages.proto'),str(N/'common/network_connection.proto')],capture_output=True,text=True)
 (N/f'porting/logs/protoc_{side}.log').write_text(result.stdout+result.stderr)
 print(side+' protobuf exit='+str(result.returncode))

# Record the state of all migrated source files and the explicitly changed ones.
manifest=json.loads((N/'porting/import_manifest.json').read_text(encoding='utf-8'))
files=set(manifest['imported_files']+manifest.get('additional_imported_files',[]))
modified=[];missing=[]
for rel in sorted(files):
 src=O/rel;dst=N/rel
 if not dst.is_file():missing.append(rel)
 elif src.is_file() and src.read_bytes()!=dst.read_bytes():modified.append(rel)
put('porting/import_verification.json',json.dumps({'missing_imports':missing,'modified_imports':modified,'note':'Generated and title-specific files are intentionally independent of originals.'},indent=2))

# Preserve all one-off scripts in the new project as well. The temporary helper
# copies remain in the old project's tmp directory; no deletion is performed.
names=['prepare_csgo_port.py','refine_csgo_port.py','fix_csgo_projects.py','continue_csgo_port.py','package_csgo_handoff.py','finalize_csgo_stage.py','verify_csgo_stage.py']
for name in names:
 src=O/'tmp'/name
 if src.is_file():
  dst=N/'porting/tools'/name;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst)
print(json.dumps({'verified_imports':len(files),'missing_imports':len(missing),'modified_imports':len(modified)}))
