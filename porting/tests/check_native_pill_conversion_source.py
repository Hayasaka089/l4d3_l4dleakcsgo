"""Execute the production demand/flow-selection handlers in a minimal SDK fixture.

This does not simulate actual physics, network delivery or the retail engine.
"""
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
manager = (ROOT / "game/server/terror/Director/DirectorItemManager.cpp").read_text(encoding="latin1")
spawn = (ROOT / "game/shared/terror/weapons/l4d_weapon_spawn.cpp").read_text(encoding="latin1")
native = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so")


def body(source, signature):
    start = source.index(signature)
    brace = source.index("{", start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


if native.exists():
    binary = native.read_bytes()
    for offset, expected in ((0xbfa538, 5.0), (0xbebdf4, 500.0), (0xc198cc, 2000.0)):
        assert struct.unpack_from("<f", binary, offset)[0] == expected
    for offset, expected in ((0xc45cb5, b"50\0"), (0xc7b412, b"25\0"), (0xc409f3, b"0.5\0")):
        assert binary[offset:offset + len(expected)] == expected

update = body(manager, "void CDirectorItemManager::Update(")
assert "UpdatePillConversion();" in update
assert "gpGlobals->curtime + 5.0f" in update
assert "AllowPillConversion()" in body(manager, "bool CDirectorItemManager::ShouldConvertPills(")
assert "DEFINE_FIELD( m_bPillConversionExcluded, FIELD_BOOLEAN )" in spawn
conversion = body(spawn, "bool CWeaponSpawn::ConvertDirectorPills(")
assert conversion.index("replacement->SetRevisitState( classname, 1 )") < conversion.index("DispatchSpawn( replacement )")
assert conversion.index("replacement->SpawnWeapon()") < conversion.index("UTIL_Remove( this );")
assert '"weapon_first_aid_kit_spawn"' in conversion and '"weapon_defibrillator_spawn"' in conversion
assert 'AddSpawnFlags( 32768 )' in body(spawn, "void CWeaponSpawn::SetRevisitState(")
assert "m_OnItemSpawn.FireOutput" not in conversion
assert "weapon->GetOwner()" in body(spawn, "CBaseEntity *CWeaponSpawn::GetDirectorSupply(")

fixture = r'''
#include <cassert>
#include <cstring>
#include <vector>
struct Vector { float flow; };
struct CBaseEntity { virtual ~CBaseEntity(){}; const char *name=""; Vector pos{0}; bool visible=false; Vector GetAbsOrigin(){return pos;} };
bool FClassnameIs(CBaseEntity *e,const char *s){return !strcmp(e->name,s);}
struct TerrorNavArea : CBaseEntity { float GetFlow(){return pos.flow;} } navArea;
struct CTerrorPlayer : CBaseEntity {
 int health=100; bool alive=true,survivor=true,kit=false,defib=false,third=false;
 TerrorNavArea area;
 bool IsSurvivor(){return survivor;} bool IsAlive(){return alive;}
 int GetHealth(){return health;} bool IsOnThirdStrike(){return third;}
 CBaseEntity *Weapon_OwnsThisType(const char *s){return ((!strcmp(s,"weapon_first_aid_kit") && kit)||(!strcmp(s,"weapon_defibrillator") && defib))?this:nullptr;}
 CBaseEntity *GetLastKnownArea(){return &area;}
} players[4];
struct Globals { int maxClients=4; } globals,*gpGlobals=&globals;
CBaseEntity *UTIL_PlayerByIndex(int i){return &players[i-1];}
CTerrorPlayer *ToTerrorPlayer(CBaseEntity *p){return dynamic_cast<CTerrorPlayer*>(p);}
struct CV {float value;float GetFloat(){return value;}bool GetBool(){return value!=0;}} director_convert_pills_critical_health{50},director_convert_pills{1};
struct CWeaponSpawn : CBaseEntity {
 CBaseEntity item;
 bool excluded=false,owned=false,used=false,fail=false;
 Vector GetAbsOrigin(){return item.pos;}
 CBaseEntity *GetDirectorSupply(){return owned?nullptr:&item;}
 bool CanConvertDirectorPills(){return !owned&&!excluded&&!used&&FClassnameIs(&item,"weapon_pain_pills");}
 bool IsDirectorPillConversionExcluded(){return excluded;}
 void ExcludeDirectorPillConversion(){excluded=true;}
 bool ConvertDirectorPills(const char *s){if(fail||!CanConvertDirectorPills())return false;item.name=s;return true;}
};
struct EHANDLE { CBaseEntity *p; EHANDLE(CBaseEntity *v=nullptr):p(v){} CBaseEntity *Get(){return p;} };
template<class T> struct CUtlVector {
 std::vector<T> data;
 int Count()const{return (int)data.size();}
 T &operator[](int i){return data[i];}
 void InsertBefore(int i,T x){data.insert(data.begin()+i,x);}
 void AddToTail(T x){data.push_back(x);}
};
#define FOR_EACH_VEC(v,i) for(int i=0;i<(v).Count();++i)
enum { TEAM_SURVIVOR=2 };
struct CDirectorTacticalServices {
 CTerrorPlayer *GetFurthestSurvivorFlow(){return &players[0];}
 bool IsVisibleToTeam(Vector,int,int,float,TerrorNavArea*,CBaseEntity *e){return e->visible;}
} tactical;
struct Challenge { bool allow=true;bool AllowPillConversion(){return allow;} } challenge;
struct Director {
 CDirectorTacticalServices *GetTacticalServices(){return &tactical;}
 Challenge *GetChallengeMode(){return &challenge;}
} director,*TheDirector=&director;
struct Nav {
 CBaseEntity *GetNearestNavArea(Vector pos,bool anyZ,float maxDist,bool los,bool ground){assert(!anyZ&&maxDist==10000&&!los&&ground);navArea.pos=pos;return &navArea;}
} nav,*TheTerrorNavMesh=&nav;
struct Rules {
 bool pz=false,coop=true,committed=false;
 bool IsGenericCooperativeMode(){return coop;}
 bool HasPlayerControlledZombies(){return pz;}
 bool IsFinaleEscapeCommitted(){return committed;}
} rules;
Rules *TerrorGameRules(){return &rules;}
struct CDirectorItemManager {
 CUtlVector<EHANDLE> m_weaponSpawns;
 bool ShouldConvertPills()const;
 bool ShouldConvertToDefib()const;
 int GetPillConversionDemand(bool&)const;
 void UpdatePillConversion();
};
'''
for sig in ("bool CDirectorItemManager::ShouldConvertPills(",
            "bool CDirectorItemManager::ShouldConvertToDefib(",
            "int CDirectorItemManager::GetPillConversionDemand(",
            "void CDirectorItemManager::UpdatePillConversion("):
    fixture += body(manager, sig) + "\n"
fixture += r'''
int main(){
 CDirectorItemManager m; players[0].area.pos.flow=1000; players[0].health=30;players[1].health=40;
 CWeaponSpawn near,far,visible,behind,owned,failed,kit,defib;
 for(auto *s:{&near,&far,&visible,&behind,&owned,&failed,&kit,&defib}){s->item.name="weapon_pain_pills";}
 near.item.pos.flow=1200;far.item.pos.flow=3100;visible.item.pos.flow=1100;visible.item.visible=true;
 behind.item.pos.flow=500;owned.item.pos.flow=1050;owned.owned=true;failed.item.pos.flow=1150;failed.fail=true;
 kit.item.name="weapon_first_aid_kit";kit.item.pos.flow=1000;
 defib.item.pos.flow=1300;
 for(auto *s:{&far,&near,&visible,&behind,&owned,&failed,&kit,&defib})m.m_weaponSpawns.AddToTail(s);
 bool need=false; assert(m.GetPillConversionDemand(need)==2&&!need);
 challenge.allow=false;m.UpdatePillConversion();assert(FClassnameIs(&near.item,"weapon_pain_pills")&&!visible.excluded);
 challenge.allow=true;rules.pz=true;m.UpdatePillConversion();assert(FClassnameIs(&near.item,"weapon_pain_pills"));
 rules.pz=false;rules.committed=true;m.UpdatePillConversion();assert(FClassnameIs(&near.item,"weapon_pain_pills"));
 rules.committed=false;m.UpdatePillConversion();
 assert(FClassnameIs(&near.item,"weapon_first_aid_kit"));
 assert(FClassnameIs(&defib.item,"weapon_pain_pills"));
 assert(visible.excluded&&behind.excluded&&FClassnameIs(&owned.item,"weapon_pain_pills"));
 assert(FClassnameIs(&failed.item,"weapon_pain_pills")&&FClassnameIs(&far.item,"weapon_pain_pills"));
 players[0].health=100;players[1].health=100;players[1].third=true;
 assert(m.ShouldConvertToDefib());m.UpdatePillConversion();assert(FClassnameIs(&defib.item,"weapon_defibrillator"));
 players[2].defib=true;assert(!m.ShouldConvertToDefib());
 // A kit already passed at the lower boundary must never suppress new demand
 // when the lead survivor backtracks.
 CDirectorItemManager backtrack; CWeaponSpawn passed, later;
 passed.item.name="weapon_first_aid_kit";passed.item.pos.flow=500;
 later.item.name="weapon_pain_pills";later.item.pos.flow=700;
 backtrack.m_weaponSpawns.AddToTail(&passed);backtrack.m_weaponSpawns.AddToTail(&later);
 players[0].health=100;players[1].third=false;players[2].defib=false;
 backtrack.UpdatePillConversion();assert(passed.excluded);
 players[0].area.pos.flow=600;players[0].health=30;
 backtrack.UpdatePillConversion();assert(FClassnameIs(&later.item,"weapon_first_aid_kit"));
}
'''
with tempfile.TemporaryDirectory(prefix="pill_conversion_", dir=ROOT / "porting/tests") as folder:
    p = Path(folder)
    (p / "test.cpp").write_text(fixture)
    (p / "test.cmd").write_text(
        '@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\n'
        'cl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    result = subprocess.run(["cmd", "/d", "/c", str(p / "test.cmd")], cwd=p, capture_output=True, text=True)
    print(result.stdout + result.stderr)
    assert result.returncode == 0
print("PASS: compiled production demand/flow selection, policy gates and source transaction order")
