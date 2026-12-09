import argparse,datetime,pathlib,hashlib,json,os,posixpath,re,xml.etree.ElementTree as ET
r=pathlib.Path.cwd().resolve()
arg=argparse.ArgumentParser(description='Register verified Terror UI dependencies without regenerating or replacing the client project.')
arg.add_argument('files',nargs='*',help='Source-root-relative paths; compile units use the isolated GameUI flags.')
arg.add_argument('--check',action='store_true')
a=arg.parse_args()
base='game/client/'
project=r/(base+'client_terror.vcxproj');vpc=r/(base+'client_terror.vpc');filters=r/(base+'client_terror.vcxproj.filters')
def read(p):
 b=p.read_bytes();nl='\r\n' if b'\r\n' in b else '\n'
 return b,b.decode('utf-8-sig').replace('\r\n','\n'),nl
p0,pt,pnl=read(project);v0,vt,vnl=read(vpc);f0,ft,fnl=read(filters)
def key(rel):return str(rel).replace('\\','/').lower()
def normalized_vpc(s):
 s=s.replace('\\','/');s=re.sub(r'(?i)^\$SRCDIR/', '../../',s)
 return posixpath.normpath(s).lower()
tags={'ClCompile','ClInclude'}
def entries(t):
 return {key(e.get('Include')):e.tag.split('}')[-1] for e in ET.fromstring(t).iter() if e.tag.split('}')[-1] in tags and e.get('Include')}
pe=entries(pt);fe=entries(ft);ve={normalized_vpc(s) for s in re.findall(r'(?im)^\s*\$File\s+"([^"]+)"',vt)}
adds=[]
for name in a.files:
 file=(r/name).resolve();rel=file.relative_to(r).as_posix()
 if not file.is_file():raise RuntimeError('Missing dependency '+rel)
 inc=os.path.relpath(file,r/'game/client').replace('\\','/')
 if file.suffix.lower() in ('.cpp','.c','.cc'):tag='ClCompile'
 elif file.suffix.lower() in ('.h','.hpp','.inc','.inl'):tag='ClInclude'
 else:raise RuntimeError('Unexpected extension '+rel)
 adds.append((rel,inc,tag))
incs=r'$(ProjectDir)terror\gameui;$(ProjectDir)terror\gameui\mod;$(ProjectDir)terror\gameui\video_services;$(TerrorSourceRoot)thirdparty\ffmpeg\include;$(TerrorSourceRoot);%(AdditionalIncludeDirectories)'
newp=[];newv=[]
for rel,inc,tag in adds:
 stem='terror_ui_dependency_'+re.sub(r'[^A-Za-z0-9_]','_',rel.rsplit('.',1)[0])+'.obj'
 win=inc.replace('/','\\')
 if key(inc) not in pe:
  if tag=='ClCompile':
   newp.extend([f'    <ClCompile Include="{win}">','      <PrecompiledHeader>NotUsing</PrecompiledHeader>',f'      <AdditionalIncludeDirectories>{incs}</AdditionalIncludeDirectories>','      <PreprocessorDefinitions>GAMEUI_EMBEDDED;GAMEUI_EXPORTS;TERROR_DLL;%(PreprocessorDefinitions)</PreprocessorDefinitions>',f'      <ObjectFileName>$(IntDir){stem}</ObjectFileName>','    </ClCompile>'])
  else:newp.append(f'    <ClInclude Include="{win}" />')
  pe[key(inc)]=tag
 if normalized_vpc(inc) not in ve:
  vp=inc if rel.startswith(base) else '$SRCDIR/'+rel
  newv.append(f'        $File "{vp}"')
  if tag=='ClCompile':
   newv.extend(['        {','            $Configuration','            {','                $Compiler','                {','                    $Create/UsePrecompiledHeader "Not Using Precompiled Headers"','                    $AdditionalIncludeDirectories "$BASE;$SRCDIR/game/client/terror/gameui;$SRCDIR/game/client/terror/gameui/mod;$SRCDIR/game/client/terror/gameui/video_services;$SRCDIR/thirdparty/ffmpeg/include;$SRCDIR"','                    $PreprocessorDefinitions "$BASE;GAMEUI_EMBEDDED;GAMEUI_EXPORTS;TERROR_DLL"',f'                    $ObjectFileName "$(IntDir){stem}"','                }','            }','        }'])
  ve.add(normalized_vpc(inc))
if newp:
 marker='  <!-- Restored pre-overlay Terror GameUI; isolated include and object settings. -->'
 assert pt.count(marker)==1
 pt=pt.replace(marker,'  <!-- Verified GameUI dependency providers. -->\n  <ItemGroup>\n'+'\n'.join(newp)+'\n  </ItemGroup>\n'+marker)
if newv:
 marker='    $Folder "Terror GameUI Embedded"\n    {'
 assert vt.count(marker)==1
 vt=vt.replace(marker,marker+'\n'+'\n'.join(newv))
# Match visual project filters to the actual registered project, not old-parent wholesale.
wanted={k:tag for k,tag in entries(pt).items() if k.startswith('terror/gameui/') or k=='../../common/gameui/objectlist.cpp'}
wanted.update({key(inc):tag for _,inc,tag in adds})
missing=[(k,tag) for k,tag in wanted.items() if k not in fe]
if missing:
 actual={key(e.get('Include')):e.get('Include') for e in ET.fromstring(pt).iter() if e.tag.split('}')[-1] in tags and e.get('Include')}
 folder='Terror GameUI Embedded'
 defined=any(e.get('Include')==folder for e in ET.fromstring(ft).iter() if e.tag.split('}')[-1]=='Filter')
 lines=['  <ItemGroup>']
 if not defined:lines.append(f'    <Filter Include="{folder}" />')
 lines.extend(f'    <{tag} Include="{actual[k]}"><Filter>{folder}</Filter></{tag}>' for k,tag in sorted(missing))
 lines.append('  </ItemGroup>')
 assert ft.count('</Project>')==1
 ft=ft.replace('</Project>','\n'.join(lines)+'\n</Project>')
ET.fromstring(pt);ET.fromstring(ft)
pitems=entries(pt)
issues=[]
for k,tag in pitems.items():
 if k.startswith('terror/gameui/') and not (r/'game/client'/k).is_file():issues.append('missing source '+k)
 if (k.startswith('terror/gameui/') or k=='../../common/gameui/objectlist.cpp') and normalized_vpc(k) not in ve:issues.append('VPC registration missing '+k)
if issues:print('\n'.join(issues))
changes=[]
for path,b,t,nl in [(project,p0,pt,pnl),(vpc,v0,vt,vnl),(filters,f0,ft,fnl)]:
 new=t.replace('\n',nl).encode('utf-8')
 if b.startswith(b'\xef\xbb\xbf'):new=b'\xef\xbb\xbf'+new
 if new!=b:changes.append((path,b,new))
print('project additions',len(newp),'vpc lines added',len(newv),'filter entries added',len(missing),'issues',len(issues))
if not a.check and changes:
 backup=r/'porting/backups'/('gameui_prime_registration_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f'))
 backup.mkdir(parents=True)
 manifest=[]
 for path,b,new in changes:
  rel=path.relative_to(r);d=backup/rel;d.parent.mkdir(parents=True,exist_ok=True);d.write_bytes(b)
  assert path.read_bytes()==b;path.write_bytes(new)
  manifest.append({'path':rel.as_posix(),'before_sha256':hashlib.sha256(b).hexdigest(),'after_sha256':hashlib.sha256(new).hexdigest(),'backup':d.relative_to(r).as_posix()})
 (backup/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8');print('backup',backup)
