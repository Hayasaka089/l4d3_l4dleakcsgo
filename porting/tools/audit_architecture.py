from pathlib import Path
import re,json,xml.etree.ElementTree as E
R=Path.cwd();ns={'m':'http://schemas.microsoft.com/developer/msbuild/2003'};active=set()
for p in R.rglob('*_terror.vcxproj'):
 if any(x in p.parts for x in ['project_archive','runtime_cache_probe']):continue
 try:
  for e in E.parse(p).findall('.//m:ClCompile',ns):
   inc=e.get('Include','')
   if inc and '$' not in inc:active.add((p.parent/inc.replace('\\','/')).resolve())
 except E.ParseError:pass
pat=re.compile(r'(?:\(\s*(?:int|unsigned int|unsigned long|DWORD|uint32)\s*\)\s*(?:this|p[A-Za-z_]\w*)\b|reinterpret_cast\s*<\s*(?:int|unsigned int|uint32|DWORD)\s*>|size_cast\s*<\s*(?:unsigned int|uint32)\s*>\s*\(\s*\(uintp\))')
prior={}
previous=R/'porting/architecture_audit.json'
previous_report=json.loads(previous.read_text()) if previous.exists() else {}
if previous.exists():
 for item in previous_report.get('candidates',[]):prior[(item['file'],item['code'])]=item.get('status')
rows=[]
for p in sorted(active):
 if not p.is_relative_to(R) or not p.exists():continue
 for n,line in enumerate(p.read_text(errors='replace').splitlines(),1):
  if pat.search(line) and not line.lstrip().startswith('//'):rows.append({'file':p.relative_to(R).as_posix(),'line':n,'code':line.strip(),'status':prior.get((p.relative_to(R).as_posix(),line.strip())) or 'needs semantic review; regex is not proof of truncation'})
warning=re.compile(r'([^\r\n]+?)\((\d+),\d+\): warning (C4311|C4302|C4312): (.*)')
warnings={}
for p in [(R/'porting/logs'/name) for name in ['build_server_bot_event_type_safety.log','build_everything_Debug_x64_controlled_verified.log','build_engine_Debug_x64_network_heap.log'] if (R/'porting/logs'/name).exists()]:
 for line in p.read_text(errors='replace').splitlines():
  if not any(code in line for code in ['warning C4311:','warning C4302:','warning C4312:']):continue
  m=warning.search(line)
  if not m:continue
  f,n,c,msg=m.groups();key=(f,n,c);warnings[key]={'file':f,'line':int(n),'code':c,'message':msg.split(' [C:')[0]}
report={'compiled_units':len(active),'candidates':rows,'compiler_pointer_warnings':list(warnings.values()),'additional_review':previous_report.get('additional_review',[]),'note':'Review pointer arithmetic separately from scalar casts, intentional sentinel values, file offsets and protocol fields. No blanket int-to-64 replacement.'}
(R/'porting/architecture_audit.json').write_text(json.dumps(report,indent=2));print('Compiled units',len(active),'candidates',len(rows),'unique pointer warnings',len(warnings));print('\n'.join(str(x) for x in rows[:14]))
