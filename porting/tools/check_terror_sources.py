"""Compile actual selected translation units with isolated x64 intermediates."""
from pathlib import Path
import argparse, subprocess, json, time, re, xml.etree.ElementTree as ET
ROOT=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser();parser.add_argument('module',choices=['client','server']);parser.add_argument('sources',nargs='+');parser.add_argument('--name',default='root');parser.add_argument('--configuration',choices=['Debug','Release'],default='Release');parser.add_argument('--platform',choices=['x64','Win32'],default='x64');args=parser.parse_args()
msbuild=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe')
obj=ROOT/'runtime/obj_check'/args.name/args.module;obj.mkdir(parents=True,exist_ok=True)
results=[]
project=ROOT/'game'/args.module/(args.module+'_terror.vcxproj')
ns={'m':'http://schemas.microsoft.com/developer/msbuild/2003'}
source_identities={str((project.parent/element.get('Include').replace('\\','/')).resolve()).lower():element.get('Include') for element in ET.parse(project).findall('.//m:ClCompile[@Include]',ns) if '$(' not in element.get('Include')}
for source in args.sources:
 identity=source_identities[str((project.parent/source.replace('\\','/')).resolve()).lower()]
 key=re.sub('[^A-Za-z0-9]+','_',source).strip('_')
 log=ROOT/'porting/logs'/('check_'+args.name+'_'+args.module+'_'+key+'.log')
 console=log.with_suffix('.console.log')
 cmd=[str(msbuild),'game/'+args.module+'/'+args.module+'_terror.vcxproj','/t:ClCompile','/p:SelectedFiles='+identity,'/p:TerrorSkipProtocolGeneration=true','/p:BuildProjectReferences=false','/p:MultiProcessorCompilation=false','/p:TerrorNoDeploy=true','/p:Configuration='+args.configuration,'/p:Platform='+args.platform,'/p:IntDir='+str(obj)+'\\','/p:OutDir='+str(obj)+'\\','/m:1','/nr:false','/nologo','/v:quiet','/fl','/flp:logfile='+str(log)]
 with console.open('w',encoding='utf-8') as out:code=subprocess.call(cmd,cwd=ROOT,stdout=out,stderr=subprocess.STDOUT)
 text=log.read_text(errors='replace') if log.exists() else ''
 # Require a compiler invocation naming the requested source, not merely exit zero.
 invoked=any('CL.exe' in l and identity.lower() in l.lower() for l in text.splitlines())
 result={'source':source,'exit_code':code,'compiler_invoked':invoked,'log':str(log.relative_to(ROOT))};results.append(result)
 print(json.dumps(result),flush=True)
 (ROOT/'porting'/('checks_'+args.name+'_'+args.module+'.json')).write_text(json.dumps(results,indent=2))

raise SystemExit(any(r['exit_code'] or not r['compiler_invoked'] for r in results))
