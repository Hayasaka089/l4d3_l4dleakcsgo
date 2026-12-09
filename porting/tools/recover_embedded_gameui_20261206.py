import subprocess,pathlib,xml.etree.ElementTree as E,hashlib,os,re,datetime,json,shutil,copy
root=pathlib.Path.cwd()
gitdir=r'C:\Users\jeffe\Downloads\l4d3-csgo-backups\20261205\old-parent.git'
retail=pathlib.Path(r'C:\Users\GUSTAVO POLONIO\Downloads\l4d2')
prefix='l4d3-csgobranch/'
commit=subprocess.check_output(['git','--git-dir='+gitdir,'rev-parse','HEAD'],text=True).strip()
def get(path): return subprocess.check_output(['git','--git-dir='+gitdir,'show',commit+':'+prefix+path])
def sha(b): return hashlib.sha256(b).hexdigest()
ns='{http://schemas.microsoft.com/developer/msbuild/2003}'
project='game/client/client_terror.vcxproj'
vpc='game/client/client_terror.vpc'
old=E.fromstring(get(project))
active=E.fromstring((root/project).read_bytes())
existing={e.get('Include','').replace('\\','/').lower() for e in active.iter() if e.tag in (ns+'ClCompile',ns+'ClInclude')}
items={}
for e in old.iter():
    v=e.get('Include','').replace('\\','/')
    if e.tag in (ns+'ClCompile',ns+'ClInclude') and (v.startswith('terror/gameui/') or v.lower()=='../../common/gameui/objectlist.cpp'):
        items[v]=e.tag[len(ns):]
changes=[]
for v in sorted(items):
    if not v.startswith('terror/gameui/'): continue
    p='game/client/'+v; q=root/p; data=get(p)
    before=q.read_bytes() if q.exists() else None
    if before==data: continue
    if before is not None:
        reference=retail/'gameui'/v.split('terror/gameui/',1)[1]
        if not reference.exists() or before!=reference.read_bytes(): raise RuntimeError('Preserve non-retail local modification: '+p)
    changes.append((p,before,data))
additions=[(v,typ) for v,typ in sorted(items.items()) if v.lower() not in existing]
assert additions and len(changes)==232, (len(additions),len(changes))
xml=(root/project).read_bytes()
newline='\r\n' if b'\r\n' in xml else '\n'
xmltxt=xml.decode('utf-8-sig')
entry=['  <!-- Restored pre-overlay Terror GameUI; isolated include and object settings. -->','  <ItemGroup>']
inc=r'$(ProjectDir)terror\gameui;$(ProjectDir)terror\gameui\mod;$(ProjectDir)terror\gameui\video_services;$(TerrorSourceRoot)thirdparty\ffmpeg\include;$(TerrorSourceRoot);%(AdditionalIncludeDirectories)'
for v,typ in additions:
    w=v.replace('/','\\')
    if typ=='ClInclude':
        entry.append(f'    <ClInclude Include="{w}" />')
    else:
        obj='terror_ui_'+re.sub(r'[^a-zA-Z0-9_]','_',v.removesuffix('.cpp'))+'.obj'
        entry += [f'    <ClCompile Include="{w}">','      <PrecompiledHeader>NotUsing</PrecompiledHeader>',f'      <AdditionalIncludeDirectories>{inc}</AdditionalIncludeDirectories>','      <PreprocessorDefinitions>GAMEUI_EMBEDDED;GAMEUI_EXPORTS;TERROR_DLL;%(PreprocessorDefinitions)</PreprocessorDefinitions>',f'      <ObjectFileName>$(IntDir){obj}</ObjectFileName>','    </ClCompile>']
entry += ['  </ItemGroup>','  <ItemDefinitionGroup>','    <Link>','      <AdditionalDependencies>$(TerrorFFmpegLibDir)avcodec.lib;$(TerrorFFmpegLibDir)avformat.lib;$(TerrorFFmpegLibDir)avutil.lib;$(TerrorFFmpegLibDir)swscale.lib;$(TerrorFFmpegLibDir)swresample.lib;Ws2_32.lib;odbc32.lib;odbccp32.lib;Shlwapi.lib;Imm32.lib;%(AdditionalDependencies)</AdditionalDependencies>','    </Link>','  </ItemDefinitionGroup>']
# Add item defaults before Microsoft.Cpp.targets; preserve the rest of the project verbatim.
marker='  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.targets"'
assert xmltxt.count(marker)==1
newxml=xmltxt.replace(marker,newline.join(entry)+newline+marker).encode('utf-8')
E.fromstring(newxml)
vbytes=(root/vpc).read_bytes()
vtext=vbytes.decode('latin1'); vnl='\r\n' if b'\r\n' in vbytes else '\n'
vlines=['','    // Restored pre-overlay Terror GameUI, source list from active prior client target.','    $Folder "Terror GameUI Embedded"','    {']
for v,typ in additions:
    w=v if v.startswith('terror/') else '$SRCDIR/common/GameUI/ObjectList.cpp'
    vlines.append(f'        $File "{w}"')
    if typ=='ClCompile':
        obj='terror_ui_'+re.sub(r'[^a-zA-Z0-9_]','_',v.removesuffix('.cpp'))+'.obj'
        vlines.extend(['        {','            $Configuration','            {','                $Compiler','                {','                    $Create/UsePrecompiledHeader "Not Using Precompiled Headers"','                    $AdditionalIncludeDirectories "$BASE;$SRCDIR/game/client/terror/gameui;$SRCDIR/game/client/terror/gameui/mod;$SRCDIR/game/client/terror/gameui/video_services;$SRCDIR/thirdparty/ffmpeg/include;$SRCDIR"','                    $PreprocessorDefinitions "$BASE;GAMEUI_EMBEDDED;GAMEUI_EXPORTS;TERROR_DLL"',f'                    $ObjectFileName "$(IntDir){obj}"','                }','            }','        }'])
vlines += ['    }','']
last=vtext.rfind('}'); assert last>0
newv=vtext[:last]+vnl.join(vlines)+vtext[last:]
# Add link requirements to VPC at top-level without disturbing current source groups.
vconfig=['','$Configuration','{','    $Linker','    {','        $AdditionalDependencies "$BASE Ws2_32.lib odbc32.lib odbccp32.lib Shlwapi.lib Imm32.lib" [$WINDOWS]','        $AdditionalDependencies "$BASE $SRCDIR/thirdparty/ffmpeg/lib/avcodec.lib $SRCDIR/thirdparty/ffmpeg/lib/avformat.lib $SRCDIR/thirdparty/ffmpeg/lib/avutil.lib $SRCDIR/thirdparty/ffmpeg/lib/swscale.lib $SRCDIR/thirdparty/ffmpeg/lib/swresample.lib" [$WIN64]','        $AdditionalDependencies "$BASE $SRCDIR/thirdparty/ffmpeg/Win32/lib/avcodec.lib $SRCDIR/thirdparty/ffmpeg/Win32/lib/avformat.lib $SRCDIR/thirdparty/ffmpeg/Win32/lib/avutil.lib $SRCDIR/thirdparty/ffmpeg/Win32/lib/swscale.lib $SRCDIR/thirdparty/ffmpeg/Win32/lib/swresample.lib" [$WIN32 && !$WIN64]','    }','}','']
# WIN32/WIN64 symbols already used by this VPC.
newv+=vnl.join(vconfig)
changes.extend([(project,xml,newxml),(vpc,vbytes,newv.encode('latin1'))])
backup=root/'porting/backups'/('gameui_embedded_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
backup.mkdir(parents=True,exist_ok=False)
manifest=[]
for p,b,a in changes:
    if b is not None:
        dest=backup/p;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(b)
    manifest.append({'path':p,'before_sha256':sha(b) if b is not None else None,'after_sha256':sha(a),'backup':str((backup/p).relative_to(root)) if b is not None else None})
(backup/'manifest.json').write_text(json.dumps({'source_commit':commit,'files':manifest},indent=2),encoding='utf-8')
for p,b,a in changes:
    dest=root/p
    assert (dest.read_bytes() if dest.exists() else None)==b, 'Concurrent change: '+p
    dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(a)
    assert sha(dest.read_bytes())==sha(a)
print('backup',backup,'files',len(changes),'project additions',len(additions),'compile',sum(t=='ClCompile' for _,t in additions),flush=True)
