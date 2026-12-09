from pathlib import Path
import json, re, shutil, hashlib
OLD=Path(r'C:\Users\jeffe\Downloads\l4d3-peru\source-sdk-2013-master\src')
NEW=Path(r'C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch')
def put(rel,text):
 p=NEW/rel; p.parent.mkdir(parents=True,exist_ok=True); p.write_text(text,encoding='utf-8')
extra=[]
for root in ['public/matchmaking/terror']:
 for p in (OLD/root).rglob('*'):
  if p.is_file():
   rel=p.relative_to(OLD); dst=NEW/rel; dst.parent.mkdir(parents=True,exist_ok=True)
   if not dst.exists(): shutil.copy2(p,dst); extra.append(str(rel))
for p in list((OLD/'public').glob('*terror*.h'))+list((OLD/'public').glob('*l4d*.h'))+[OLD/'public/matchmaking/iterror_match_host.h']:
 if p.exists():
  dst=NEW/p.relative_to(OLD)
  if not dst.exists(): shutil.copy2(p,dst); extra.append(str(p.relative_to(OLD)))
for side in ['client','server']:
 p=NEW/f'game/{side}/{side}_terror.vpc'; text=p.read_text()
 # These weapons/HUD were never added to the CSGO base. Excluding nonexistent
 # entries in the old VPC binary produces noisy output and can crash it.
 text=re.sub(r'^.*-\$File[^\r\n]*cstrike[\\/][^\r\n]*\r?\n','',text,flags=re.M)
 text=text.replace('$ImpLib matchmaking [$TERROR]', '$ImpLib "$SRCDIR/runtime/left4dead3/bin/matchmaking" [$TERROR]')
 put(str(p.relative_to(NEW)),text)

# Build a minimal native launcher EXE project instead of inheriting CSGO's
# publisher-specific newdat/Perforce hooks and CSGO's output directories.
put('launcher_main/launcher_main_terror.vpc',r'''$Macro SRCDIR ".."
$Macro OUTBINNAME "left4dead3"
$Macro OUTBINDIR "$SRCDIR/runtime"
$Include "$SRCDIR/vpc_scripts/source_exe_base.vpc"
$Configuration
{
 $Compiler
 {
  $PreprocessorDefinitions "$BASE;TERROR"
  $ForceIncludes " "
 }
 $PreBuildEvent { $CommandLine "" }
 $PostBuildEvent
 {
  $CommandLine "copy /y $QUOTE$(TargetPath)$QUOTE $QUOTE$OUTBINDIR/left4dead3.exe$QUOTE"
 }
}
$Configuration "Debug"
{
 $General { $OutputDirectory "Debug_terror" $IntermediateDirectory "Debug_terror" }
}
$Configuration "Release"
{
 $General { $OutputDirectory "Release_terror" $IntermediateDirectory "Release_terror" }
}
$Project "Launcher Main (Terror)"
{
 $Folder "Source Files"
 {
  -$File "$SRCDIR/public/tier0/memoverride.cpp"
  $File "main_terror.cpp"
 }
 $Folder "Link Libraries"
 {
  -$File "$LIBPUBLIC/tier0.lib"
  -$File "$LIBPUBLIC/tier1.lib"
  -$File "$LIBPUBLIC/vstdlib.lib"
 }
}
''')

# Keep the old allocator override unchanged for CS:GO. Only the new matchmaking
# target uses the corrected CRT signatures for modern Visual Studio.
mem=(NEW/'public/tier0/memoverride.cpp').read_text(errors='replace')
mem=mem.replace('void *_recalloc_base( void *pMem, size_t nSize )',
 'void *_recalloc_base( void *pMem, size_t nCount, size_t nElementSize )')
mem=mem.replace('void *_recalloc_base( void *pMem, size_t nCount, size_t nElementSize )\n{',
 'void *_recalloc_base( void *pMem, size_t nCount, size_t nElementSize )\n{\n\tsize_t nSize = nCount * nElementSize;')
mem=mem.replace('_recalloc_base( ptr, size * count )','_recalloc_base( ptr, count, size )')
mem=mem.replace('size_t _msize_base( void *pMem )','size_t _msize_base( void *pMem ) noexcept')
put('public/tier0/memoverride_terror.cpp',mem)
p=NEW/'matchmaking/matchmaking_terror.vpc'; mm=p.read_text()
mm += '''\n$Project\n{\n $Folder "Source Files"\n {\n  -$File "$SRCDIR/public/tier0/memoverride.cpp"\n  $File "$SRCDIR/public/tier0/memoverride_terror.cpp"\n }\n}\n'''
put(str(p.relative_to(NEW)),mm)

# Audit the supplied tree without downloading or substituting incompatible
# libraries from the old engine.
lfs=[]
for p in NEW.rglob('*'):
 if not p.is_file() or p.stat().st_size>1024: continue
 try:
  data=p.read_bytes()
  if data.startswith(b'version https://git-lfs.github.com/spec/v1'):
   lfs.append({'path':str(p.relative_to(NEW)).replace('\\','/'),'pointer':data.decode(errors='replace').strip()})
 except OSError: pass
put('porting/lfs_missing.json',json.dumps(lfs,indent=2))

# Stable source-level change inventory for a fresh Work chat.
manifest=json.loads((NEW/'porting/import_manifest.json').read_text(encoding='utf-8'))
manifest['additional_imported_files']=extra
put('porting/import_manifest.json',json.dumps(manifest,indent=2,ensure_ascii=False))
print(json.dumps({'additional_imports':len(extra),'missing_lfs_objects':len(lfs)}))
