from pathlib import Path
import shutil, hashlib, json, re, datetime

OLD = Path(r'C:\Users\jeffe\Downloads\l4d3-peru\source-sdk-2013-master\src')
NEW = Path(r'C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch')
PORT = NEW / 'porting'
SKIP = {'.bak', '.obj', '.pdb', '.ilk', '.log', '.lnk', '.sdf', '.opensdf', '.pch'}
copied, conflicts, missing = [], [], []

def write(rel, text):
    p = NEW / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(text, encoding='utf-8')

def copy_new(src, rel):
    dst = NEW / rel
    if dst.exists():
        if dst.read_bytes() != src.read_bytes():
            raise RuntimeError('Refusing to overwrite existing file: ' + str(dst))
        return
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)
    copied.append(str(rel).replace('\\', '/'))

def import_tree(rel):
    root = OLD / rel
    if not root.exists(): return
    for p in sorted(root.rglob('*')):
        if not p.is_file() or p.suffix.lower() in SKIP: continue
        if any(x.lower() in {'debug','release','_vpc_', '.git', '__pycache__'} or x.lower().startswith(('debug_', 'release_')) for x in p.relative_to(root).parts): continue
        if p.suffix.lower() not in {'.cpp','.h','.hpp','.c','.inl','.inc','.vpc','.nut','.rc','.ico','.res','.txt'}: continue
        copy_new(p, p.relative_to(OLD))

PORT.mkdir(parents=True, exist_ok=True)
for rel in ['game/client/terror','game/server/terror','game/shared/terror','matchmaking/terror',
            'game/client/cstrike','game/server/cstrike','game/shared/cstrike']:
    import_tree(rel)

# Preserve the old manifests; use the CSGO common base, never replace it with CSS.
for side in ('client','server'):
    rel = f'game/{side}/{side}_terror.vpc'
    text = (OLD / rel).read_text(encoding='utf-8-sig', errors='replace')
    write('porting/legacy/' + rel, text)
    text = text.replace('$Macro GAMENAME \t"left4dead3"', '$Macro GAMENAME "left4dead3"')
    # Keep all runtime outputs inside this new source tree.
    text = text.replace('$Include "$SRCDIR\\game\\'+side+'\\'+side+'_base.vpc"',
        '$Include "$SRCDIR\\game\\'+side+'\\'+side+'_base_terror.vpc"')
    text = re.sub(r'\$ImpLib matchmaking \[\$TERROR\]', '$ImpLib "$SRCDIR\\\\runtime\\\\left4dead3\\\\bin\\\\matchmaking" [$TERROR]', text)
    write(rel, text)
    base = (NEW / f'game/{side}/{side}_base.vpc').read_text(errors='replace')
    base = re.sub(r'\$Macro OUTBINDIR[^\r\n]*', '$Macro OUTBINDIR "$SRCDIR/runtime/left4dead3/bin"', base, count=1)
    # Separate generated protocol outputs from CSGO projects.
    base = re.sub(r'\$Macro GENERATED_PROTO_DIR[^\r\n]*', '$Macro GENERATED_PROTO_DIR "$SRCDIR/game/'+side+'/generated_proto_terror"', base, count=1)
    if side == 'server': base = '$Macro OUTBINNAME "server"\n' + base
    write(f'game/{side}/{side}_base_terror.vpc', base)
    # Import dependencies that don't exist in CSGO. Snapshot conflicting old files
    # for deliberate adaptation; leave the active CSGO common sources untouched.
    for token in re.findall(r'"([^"\r\n]+\.(?:cpp|h|hpp|inl|vpc|c|inc))"', text, re.I):
        token = token.replace('$SRCDIR', str(OLD)).replace('\\', '/')
        if '$' in token: continue
        src = Path(token) if Path(token).is_absolute() else OLD / 'game' / side / token
        src = src.resolve()
        if not src.is_relative_to(OLD): continue
        relpath = src.relative_to(OLD)
        dst = NEW / relpath
        if not src.is_file():
            if not dst.is_file(): missing.append(str(relpath).replace('\\','/'))
            continue
        if not dst.exists(): copy_new(src, relpath)
        elif src.read_bytes() != dst.read_bytes():
            snapshot = NEW / 'porting/legacy' / relpath
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, snapshot)
            conflicts.append(str(relpath).replace('\\','/'))

mm = (OLD/'matchmaking/matchmaking_terror.vpc').read_text()
mm = mm.replace('$SRCDIR\\..\\game\\left4dead3\\bin', '$SRCDIR\\runtime\\left4dead3\\bin')
# Never publish Terror's import library over CSGO's shared library.
mm = re.sub(r' \$PostBuildEvent \[\$WIN64\].*?\n \}', '', mm, flags=re.S)
write('matchmaking/matchmaking_terror.vpc', mm)

# Native CSGO launcher projects, separate output and object directories.
launcher = (NEW/'launcher/launcher.vpc').read_text(errors='replace')
launcher = launcher.replace('$SRCDIR\\..\\game\\bin', '$SRCDIR\\runtime\\bin')
launcher = launcher.replace('"launcher.cpp"','"launcher_terror.cpp"')
launcher = launcher.replace('$Project "launcher"', '$Project "Launcher (Terror)"')
launcher = launcher.replace('$BASE;LAUNCHERONLY', '$BASE;LAUNCHERONLY;TERROR')
write('launcher/launcher_terror.vpc', launcher + '\n$Configuration "Debug"\n{\n $General\n {\n  $IntermediateDirectory "Debug_terror"\n  $OutputDirectory "Debug_terror"\n }\n}\n$Configuration "Release"\n{\n $General\n {\n  $IntermediateDirectory "Release_terror"\n  $OutputDirectory "Release_terror"\n }\n}\n')
launchercpp = (NEW/'launcher/launcher.cpp').read_text(errors='replace')
launchercpp = launchercpp.replace('"csgo"','"left4dead3"')
write('launcher/launcher_terror.cpp', launchercpp)
main = (NEW/'launcher_main/launcher_main.vpc').read_text(errors='replace')
main = re.sub(r'\$Macro OUTBINNAME[^\r\n]*', '', main)
main = main.replace('$SRCDIR\\..\\game', '$SRCDIR\\runtime')
main = '$Macro OUTBINNAME "left4dead3"\n' + main
main = main.replace('"main.cpp"', '"main_terror.cpp"')
main += '\n$Configuration\n{\n $Compiler\n {\n  $PreprocessorDefinitions "$BASE;TERROR"\n }\n}\n'
for config in ('Debug','Release'):
    main += f'\n$Configuration "{config}"\n{{\n $General\n {{\n  $IntermediateDirectory "{config}_terror"\n  $OutputDirectory "{config}_terror"\n }}\n}}\n'
write('launcher_main/launcher_main_terror.vpc', main)
copy_new(NEW/'launcher_main/main.cpp', Path('launcher_main/main_terror.cpp'))

# New project identities leave original CSGO project mappings intact.
projects = '''// L4D3 projects: deliberately separate from CS:GO identities.
$Project "client_terror" { "game/client/client_terror.vpc" [$WINDOWS] }
$Project "server_terror" { "game/server/server_terror.vpc" [$WINDOWS] }
$Project "matchmaking_terror" { "matchmaking/matchmaking_terror.vpc" [$WINDOWS] }
$Project "launcher_terror" { "launcher/launcher_terror.vpc" [$WINDOWS] }
$Project "launcher_main_terror" { "launcher_main/launcher_main_terror.vpc" [$WINDOWS] }
$Group "terror"
{
 "client_terror"
 "server_terror"
 "matchmaking_terror"
 "launcher_terror"
 "launcher_main_terror"
}
'''
write('vpc_scripts/terror_projects.vgc', projects)
default = NEW/'vpc_scripts/default.vgc'
content = default.read_text(errors='replace')
if 'terror_projects.vgc' not in content:
    shutil.copy2(default, PORT/'default.vgc.before-terror')
    content += '\n$Include "vpc_scripts/terror_projects.vgc"\n'
    default.write_text(content, encoding='utf-8')
write('CreateTerrorSolution.bat', '''@echo off
setlocal
pushd "%~dp0"
if not exist porting\\logs mkdir porting\\logs
devtools\\bin\\vpc.exe /csgo /define:TERROR +terror /mksln l4d3_terror.sln > porting\\logs\\generate_terror.log 2>&1
set "result=%errorlevel%"
type porting\\logs\\generate_terror.log
popd
exit /b %result%
''')
for rel in ['runtime/bin','runtime/left4dead3/bin','porting/logs']:
    (NEW/rel).mkdir(parents=True, exist_ok=True)
write('runtime/README.md', '''# Runtime separado de L4D3

Salida prevista: left4dead3.exe, bin/ para el motor y launcher,
left4dead3/bin/ para client, server y matchmaking.
NO es un juego ejecutable todavia. No copiar DLL de L4D2 sobre DLL de CSGO.
Montaje de L4D2, verificacion de instalacion, steam_appid y gameinfo quedan
pendientes hasta resolver los contratos de la nueva rama. No se incluye
contenido comercial ni se presupone independencia de CSGO.
''')

# Record game changes hidden in shared old files, even if not explicitly listed.
guarded = []
for root in ['game','public','common','matchmaking']:
    for p in (OLD/root).rglob('*'):
        if p.suffix.lower() not in {'.cpp','.h','.inl'} or not p.is_file(): continue
        rel = p.relative_to(OLD)
        if 'terror' in [s.lower() for s in rel.parts]: continue
        data = p.read_bytes()
        if b'TERROR' not in data: continue
        dst = NEW/rel
        if dst.exists() and data != dst.read_bytes():
            snapshot = PORT/'legacy'/rel
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(p, snapshot)
            guarded.append(str(rel).replace('\\','/'))

report = {'created_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'old_source': str(OLD), 'new_source': str(NEW), 'imported_files': sorted(copied),
          'referenced_common_conflicts': sorted(set(conflicts)),
          'terror_guarded_common_conflicts': sorted(set(guarded)),
          'unresolved_literal_references': sorted(set(missing)),
          'status': 'source staging, not a completed or validated engine port'}
write('porting/import_manifest.json', json.dumps(report, indent=2, ensure_ascii=False))
write('AGENTS.md', '''# L4D3 on the CSGO branch

- Source root is this directory. Previous game: C:/Users/jeffe/Downloads/l4d3-peru/source-sdk-2013-master/src.
- Read porting/STATUS.md and porting/import_manifest.json before continuing.
- Preserve the CSGO client/server/launcher/matchmaking projects. L4D3 has separate *_terror VPCs.
- Terror changes to common engine/game files must be guarded with #ifdef TERROR.
- Never replace CSGO common files wholesale with CSS files. porting/legacy contains comparison snapshots only.
- Keep entities in their existing owning files. New entity pairs use PascalCase and must be registered in VPC.
- runtime/ is the only L4D3 binary output. Never publish over the old game or CSGO output.
- Do not claim the game works until generation, compilation and launch have actually succeeded.
- The intended content prerequisite is installed L4D2; independence from CSGO is not yet verified.
''')
print(json.dumps({k:len(v) for k,v in report.items() if isinstance(v,list)}, indent=2))
