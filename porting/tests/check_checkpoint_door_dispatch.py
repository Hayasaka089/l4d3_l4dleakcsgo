"""Mounted c1m2 geometry and extracted production checkpoint notification regression."""
import pathlib
import re
import struct
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
runtime = ROOT / "porting/runtime_campaign_probe_20261129/left4dead3"
gameinfo = (runtime / "gameinfo.txt").read_text()
paths = [runtime] + [pathlib.Path(p) for p in re.findall(r'^\s*game\s+"([A-Za-z]:/[^"]+)"', gameinfo, re.M)]
bsp = next(p / "maps/c1m2_streets.bsp" for p in paths if (p / "maps/c1m2_streets.bsp").is_file())
b = bsp.read_bytes()
assert b[:4] == b"VBSP"
def lump(i):
    offset, size, version, fourcc = struct.unpack_from("<4i", b, 8 + i*16)
    assert not fourcc
    return b[offset:offset+size]
entities = {}
for block in re.findall(r'\{[^{}]*\}', lump(0).decode("latin1")):
    d = dict(re.findall(r'"([^"]*)"\s*"([^"]*)"', block))
    if d.get("classname") in ("info_changelevel", "prop_door_rotating_checkpoint"):
        entities[d["targetname"]] = d
def origin(name):
    return tuple(map(float, entities[name]["origin"].split()))
def center(name):
    d = entities[name]
    box = struct.unpack_from("<9f", lump(14), int(d["model"][1:])*48)
    return tuple((box[i]+box[i+3])/2+box[i+6] for i in range(3))
entry = origin("checkpoint_entrance")
exit = origin("checkpoint_exit")
destination = center("c1m2_c1m3_changelevel")
assert entities["c1m2_c1m3_changelevel"]["map"] == "c1m3_mall"
assert entities["c1m1_c1m2_changelevel"]["map"] == "c1m2_streets"
assert entities["checkpoint_entrance"]["spawnpos"] == "1"
assert sum((a-b)**2 for a,b in zip(entry,destination)) < 2000**2
assert sum((a-b)**2 for a,b in zip(exit,destination)) > 2000**2

elf = pathlib.Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so").read_bytes()
for site, target, input_addr, name in (
    (0x7d5c7a,0x66cf70,0xccb04c,b"CheckpointDoorOpened"),
    (0x7d700a,0x66cf70,0xccb063,b"CheckpointDoorClosed"),
):
    assert elf[site] == 0xe8
    assert site+5+struct.unpack_from("<i",elf,site+1)[0] == target
    assert elf[input_addr:input_addr+len(name)+1] == name+b"\0"
    assert bytes.fromhex("0000fa44") in elf[site-40:site]
assert elf[0xcb1c9a:0xcb1c9a+17] == b"info_changelevel\0"

def extract(path, signature):
    text = (ROOT/path).read_text(encoding="latin1")
    start = text.index(signature)
    brace = text.index("{",start)
    end = brace+1
    depth = 1
    while depth:
        depth += (text[end]=="{")-(text[end]=="}")
        end += 1
    return text[start:end]

prefix = r"""
#include <cassert>
#include <cstring>
#include <cstdio>
#include <vector>
struct Vector { double x,y,z; Vector operator-(Vector b)const{return {x-b.x,y-b.y,z-b.z};} double LengthSqr()const{return x*x+y*y+z*z;} };
struct variant_t {};
struct inputdata_t {};
struct Globals { float curtime=42; } globals,*gpGlobals=&globals;
struct CBaseEntity {
 Vector pos{}; virtual ~CBaseEntity()=default;
 Vector GetAbsOrigin(){return pos;}
 virtual bool AcceptInput(const char*,CBaseEntity*,CBaseEntity*,variant_t,int){return false;}
 void* edict(){return this;}
};
struct InfoChangelevel: CBaseEntity {
 bool m_bCheckpointDoorOpen=false,m_bChanging=false,m_bDoorJustClosed=false;
 int thinks=0,calls=0; float next=-1; CBaseEntity *activator=nullptr,*caller=nullptr;
 void SetNextThink(float t){next=t;}
 void CheckpointThink(){++thinks;}
 void OnCheckpointDoorOpened(inputdata_t&);
 void OnCheckpointDoorClosed(inputdata_t&);
 bool AcceptInput(const char* name,CBaseEntity*a,CBaseEntity*c,variant_t,int output)override{
  assert(output==0); ++calls; activator=a; caller=c; inputdata_t data;
  if(!strcmp(name,"CheckpointDoorOpened"))OnCheckpointDoorOpened(data);
  else if(!strcmp(name,"CheckpointDoorClosed"))OnCheckpointDoorClosed(data);
  else assert(false);
  return true;
 }
};
struct CGlobalEntityList {
 std::vector<CBaseEntity*> entities;
 CBaseEntity* FindEntityByClassname(CBaseEntity* prior,const char* name){
  assert(!strcmp(name,"info_changelevel"));
  bool next=prior==nullptr;
  for(auto e:entities){if(next)return e;if(e==prior)next=true;}
  return nullptr;
 }
 CBaseEntity* FindEntityByClassnameNearest(const char*,const Vector&,float);
} gEntList;
constexpr float MAX_TRACE_LENGTH=100000;
struct Door: CBaseEntity {
 CBaseEntity* user=nullptr;
 Vector WorldSpaceCenter(){return pos;}
 CBaseEntity* GetActivator(){return user;}
"""
notification = extract("game/server/props.cpp","void NotifyCheckpoint( const char *input )")
nearest = extract("game/server/entitylist.cpp","CBaseEntity *CGlobalEntityList::FindEntityByClassnameNearest(")
opened = extract("game/server/triggers.cpp","void InfoChangelevel::OnCheckpointDoorOpened(")
closed = extract("game/server/triggers.cpp","void InfoChangelevel::OnCheckpointDoorClosed(")
def vec(p): return "{"+",".join(map(str,p))+"}"
tests = f"""
int main(){{
 InfoChangelevel target; target.pos={vec(destination)};
 gEntList.entities={{&target}}; // same-map entrance brush removed by Spawn
 Door start,finish; CBaseEntity player;
 start.pos={vec(exit)}; finish.pos={vec(entry)}; finish.user=&player;
 start.NotifyCheckpoint("CheckpointDoorOpened");
 assert(target.calls==0&&!target.m_bCheckpointDoorOpen);
 finish.NotifyCheckpoint("CheckpointDoorOpened");
 assert(target.calls==1&&target.m_bCheckpointDoorOpen&&target.next==42);
 assert(target.activator==&player&&target.caller==&finish);
 finish.NotifyCheckpoint("CheckpointDoorClosed");
 assert(target.calls==2&&!target.m_bCheckpointDoorOpen&&target.m_bDoorJustClosed&&target.thinks==1);
 target.m_bChanging=true;
 finish.NotifyCheckpoint("CheckpointDoorClosed");
 assert(target.thinks==1);
 puts("Mounted BSP checkpoint notification regression passed");
}}
"""
with tempfile.TemporaryDirectory(prefix="checkpoint_dispatch_",dir=ROOT/"porting/tests",ignore_cleanup_errors=True) as tmp:
    work=pathlib.Path(tmp)
    (work/"test.cpp").write_text(prefix+notification+"\n};\n"+nearest+"\n"+opened+"\n"+closed+"\n"+tests)
    setup=pathlib.Path("C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat")
    command=work/"check.cmd"
    command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    print("Mounted BSP:",bsp.resolve(),flush=True)
    subprocess.run(["cmd.exe","/d","/c",str(command)],cwd=work,check=True)
