"""Validate the unreachable retail initial policy and execute actual replacement code."""
from pathlib import Path
import re
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'game/shared/terror/weapons/l4d_weapon_spawn.cpp').read_text(encoding='latin1')
manager = (ROOT / 'game/server/terror/Director/DirectorItemManager.cpp').read_text(encoding='latin1')
native = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so')


def body(signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


if native.is_file():
    b = native.read_bytes()
    def target(addr):
        assert b[addr] == 0xe8
        return addr + 5 + struct.unpack_from('<i', b, addr + 1)[0]
    assert target(0x897b40) == 0x4f6790
    assert b[0x897b45:0x897b49] == bytes.fromhex('84c07577')
    assert target(0x897b6f) == 0x865b00
    assert b[0x897b74:0x897b79] == bytes.fromhex('83f8027547')
    assert target(0x897b8a) == 0x895bc0
    assert target(0x865b19) == 0x8b3750
    assert target(0x8b3756) == 0x4f6790
    assert b[0x8b375d:0x8b3761] == bytes.fromhex('84c07413')
    assert b[0x8b3766:0x8b3768] == bytes.fromhex('b202')
    # No alternate direct caller in the executable text. ELF file offsets
    # coincide with actual VAs, unlike the +0x10000 decompiler export.
    start, end = 0x365810, 0xbe0000
    callers = [i for m in re.finditer(b'\xe8', b[start:end])
               if (i := start + m.start()) + 5 + struct.unpack_from('<i', b, i+1)[0] == 0x895bc0]
    assert callers == [0x897b8a], callers
    # Retail co-op writes count 1 before DispatchSpawn in both branches.
    assert b[0x895475:0x89547f] == bytes.fromhex('c7814c14000001000000')
    assert b[0x895618:0x895622] == bytes.fromhex('c7814c14000001000000')
    assert b[0x895288:0x89528a] == bytes.fromhex('73c6')  # <= lower bound

# Keep retail registrations but don't fabricate gameplay consumers.
assert manager.count('director_vs_convert_pills') == 2  # identifier + name
assert manager.count('director_convert_pills_to_defib_health') == 2

fixture = r'''
#include <cassert>
#include <cstring>
#include <string>
#define NULL_STRING nullptr
using string_t=const char*;
const char *AllocPooledString(const char *s){return s;}
bool FStrEq(const char *a,const char *b){return !strcmp(a,b);}
struct CBaseEntity {
 virtual ~CBaseEntity(){};
 int pos=0,angles=0; bool removed=false,active=false;
 int GetAbsOrigin(){return pos;} int GetAbsAngles(){return angles;}
 void SetAbsOrigin(int p){pos=p;}void SetAbsAngles(int a){angles=a;}
 bool IsMarkedForDeletion(){return removed;}void Activate(){active=true;}
};
struct CWeaponSpawn : CBaseEntity {
 bool eligible=true,m_bPillConversionExcluded=false,dispensed=false;
 int flags=0,m_count=5,m_remaining=5;
 string_t m_iszSelectedWeapon=nullptr;
 std::string entityClass;
 bool CanConvertDirectorPills()const{return eligible&&!m_bPillConversionExcluded;}
 CBaseEntity *GetDirectorSupply(){return dispensed?this:nullptr;}
 void AddSpawnFlags(int f){flags|=f;}
 void SetRevisitState(const char*,int);
 void SpawnWeapon();
 bool ConvertDirectorPills(const char*);
};
CWeaponSpawn next; CBaseEntity wrong;
int fail=0,removals=0;std::string requested;
CBaseEntity *CreateEntityByName(const char *s){requested=s;next=CWeaponSpawn{};next.entityClass=s;return fail==1?nullptr:fail==2?&wrong:&next;}
int DispatchSpawn(CBaseEntity *p){assert(p==&next&&next.flags==32768&&next.m_count==1);return fail==3?-1:0;}
void CWeaponSpawn::SpawnWeapon(){assert(active);dispensed=fail!=4;}
void UTIL_Remove(CBaseEntity *e){e->removed=true;++removals;}
'''
fixture += body('void CWeaponSpawn::SetRevisitState(') + '\n'
fixture += body('bool CWeaponSpawn::ConvertDirectorPills(') + '\n'
fixture += r'''
int main(){
 CWeaponSpawn original;original.pos=123;original.angles=45;
 assert(!original.ConvertDirectorPills("weapon_adrenaline"));assert(!original.removed);
 original.eligible=false;assert(!original.ConvertDirectorPills("weapon_first_aid_kit"));original.eligible=true;
 for(fail=1;fail<=4;++fail){
  assert(!original.ConvertDirectorPills("weapon_first_aid_kit"));
  assert(!original.removed&&!original.m_bPillConversionExcluded&&original.m_remaining==5);
  if(fail>=3)assert(next.removed);
 }
 fail=0;assert(original.ConvertDirectorPills("weapon_first_aid_kit"));
 assert(original.removed&&original.m_bPillConversionExcluded);
 assert(requested=="weapon_first_aid_kit_spawn"&&next.pos==123&&next.angles==45);
 assert(next.active&&next.dispensed&&!next.removed&&next.m_count==1&&next.m_remaining==1&&next.flags==32768);
 assert(FStrEq(next.m_iszSelectedWeapon,"weapon_first_aid_kit"));
 CWeaponSpawn second;assert(second.ConvertDirectorPills("weapon_defibrillator"));
 assert(requested=="weapon_defibrillator_spawn"&&next.m_remaining==1&&second.removed);
}
'''
with tempfile.TemporaryDirectory(prefix='medical_replacement_', dir=ROOT / 'porting/tests') as folder:
    p = Path(folder)
    (p / 'test.cpp').write_text(fixture)
    (p / 'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    result = subprocess.run(['cmd', '/d', '/c', str(p / 'test.cmd')], cwd=p, capture_output=True, text=True)
    print(result.stdout + result.stderr)
    assert result.returncode == 0
print('PASS: native initial gate/caller bytes, compiled replacement transaction and single-count supplies')
