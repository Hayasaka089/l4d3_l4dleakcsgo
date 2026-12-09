"""Verify native ConVar constructors/branches and execute extracted music decisions."""
from pathlib import Path
import mmap
import re
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
BANK = ROOT / 'game/server/terror/Director/DirectorMusicBanks.cpp'
MUSIC = ROOT / 'game/server/terror/Music.cpp'
VISION = ROOT / 'game/shared/terror/ZombieBot/Infected/ZombieBotVision.cpp'
VISION_HEADER = VISION.with_suffix('.h')
PLAYER = ROOT / 'game/server/terror/TerrorPlayer.cpp'
NATIVE = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so')


def body(source, signature):
    begin = source.index(signature)
    pos = source.index('{', begin)
    depth = 1
    while depth:
        pos += 1
        depth += (source[pos] == '{') - (source[pos] == '}')
    return source[begin:pos+1] + '\n'


melee = body(PLAYER.read_text(encoding='latin1'), 'void CTerrorPlayer::OnMeleeAttack(')
assert melee.index('m_lastMeleeAttack =') < melee.index('music->OnWeaponFired()') < melee.index('GetActiveTerrorWeapon()')

with NATIVE.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as raw:
    phoff = struct.unpack_from('<I', raw, 28)[0]
    entsize, count = struct.unpack_from('<HH', raw, 42)
    segments = [struct.unpack_from('<8I', raw, phoff+i*entsize) for i in range(count)]

    def offset(addr):
        for kind, off, va, _, size, _, _, _ in segments:
            if kind == 1 and va <= addr < va+size:
                return off+addr-va
        raise AssertionError(hex(addr))

    def code(addr, value):
        expected = bytes.fromhex(value)
        off = offset(addr)
        assert raw[off:off+len(expected)] == expected, hex(addr)

    def integer(addr):
        return struct.unpack_from('<I', raw, offset(addr))[0]

    def string(addr):
        off = offset(addr)
        end = raw.find(b'\0', off)
        assert end >= off
        return raw[off:end].decode('ascii')

    constructors = (
        (0x3a7f11, 'director_music_dynamic_mob_size', '25', 0xfeecbc),
        (0x3a7f59, 'director_music_dynamic_mobstop_size', '8', 0xfeec5c),
        (0x3a7fa1, 'director_music_dynamic_scanmobstop_size', '3', 0xfeebfc),
        (0x3ae655, 'z_mob_music_size', '2', 0xffe81c),
        (0x3ae815, 'music_dynamic_attack_CI_distmax', '2400', 0xffe57c),
    )
    for addr, name, default, parent in constructors:
        code(addr, 'c70424')
        code(addr-8, 'c7442404')
        code(addr-16, 'c7442408')
        code(addr-24, 'c744240c00400000')
        assert integer(addr+3)+0x1c == parent
        assert string(integer(addr-4)) == name
        assert string(integer(addr-12)) == default
    for addr, key in ((0xd0d1fd, 'MusicDynamicMobSpawnSize'),
                      (0xcecb2a, 'MusicDynamicMobStopSize'),
                      (0xcecb42, 'MusicDynamicMobScanStopSize')):
        assert string(addr) == key
    code(0x9f24ba, 'e80181e7ff39c30f8e')  # global > start threshold
    code(0x9f24c7, 'a11ce8ff00')           # required approaching count
    code(0x9f2675, '0f8443020000')         # non-neutral branch
    code(0x9f28e9, 'e81239f7ff')           # NAV visibility predicate
    code(0x9f2967, 'ff922004000084c00f84') # directional predicate
    code(0x9f29bd, '0f2f702c')             # distance <= maximum
    code(0x9f2a04, '0f8cd6fbffff')         # scan only until required count
    code(0x9f2c7c, '3b42300f8c')           # local >= required count
    assert string(0xced188) == '%s Music::OnMobApproachingNear : %i\n'
    code(0x8e2c1f, 'e89c79f8ff39c30f8f')  # global > stop; short circuit
    code(0x8e2c4e, 'e86d79f8ff39c30f8e')  # local > stop
    code(0x9f23b8, 'c787b42e0000cdcccc3d')
    code(0x9f2472, 'c787b42e00000000803f')
    code(0x9f1f9c, 'e81f86e7ff')
    code(0x9f23d7, 'e8846aeeff')
    code(0x8d8e6d, '8998dc010000')
    code(0x8de46d, 'c787f002000000000000')
    code(0x8de495, 'c7878402000000000000')
    code(0x8de9eb, '83878402000001')
    code(0x8de9f2, '0f2f6dbc0f86')
    code(0x8deb49, 'ff929c050000')
    code(0x8deb54, 'ff92b400000085c0742a')
    code(0x8deb5e, '8387f002000001')
    assert integer(0xd11e68+0x59c) == 0x8c2d70
    assert integer(0xd19cc8+0xb4) == 0x52e460
    assert integer(0xd0b6a8+0x420) == 0x3ef130
    code(0x8e21d2, '8b9fdc01000085db')
    code(0x8e23ce, 'c787dc01000000000000')
    code(0x9c96a9, 'c683b93a000001')
    # Melee (BashWithItem) sets the identical embedded Music latch.
    code(0x562d43, 'e808e94400')
    code(0x9b16c8, 'c683b93a000001')
    assert string(0xd047ea) == 'Item:%s'
    assert string(0xd047f2) == 'BashWithItem'
    # Cached vision target is produced by its own timed candidate scan.
    # It is neither a fresh generic threat selection nor a music-owned field.
    assert string(0xd19be8) == 'ZombieBotVision::Update'
    assert integer(0xd19cc8+0xa8) == 0xa47c40
    code(0x52e46c, '8b9248010000')
    code(0xa47a0a, 'c78348010000ffffffff')
    code(0xa47bee, 'c78748010000ffffffff')
    code(0xa47e9b, 'ff90dc00000084c075db')
    code(0xa47eb9, 'ff922c010000')
    code(0xa47ece, '73b0')
    code(0xa481bd, 'e84edcf1ff')
    code(0xa47efc, 'ff90d000000084c0')
    code(0xa47fc7, '898648010000')
    code(0xa48335, 'c78648010000ffffffff')
    code(0x9d4107, '8b8004400000') # GetSenseFlags
    code(0xa48180, 'f6830440000001')
    code(0xa47cf7, 'a13cbcfd00')
    code(0xa47da9, 'f30f591500bebe00')
    code(0xa48240, 'c744240400000040c704240000803f')
    code(0xa481ca, 'f30f1035b068c300')
    assert struct.unpack_from('<f', raw, offset(0xc368b0))[0] == 40000
    code(0x8e0c1f, 'c6470500')
    code(0x8e218a, 'f30f1080ec0b0000')

bank = BANK.read_text()
music = MUSIC.read_text()
for _, name, default, _ in constructors:
    pattern = re.compile(r'\bConVar\s+\w+\s*\(\s*"' + name + r'"\s*,\s*"' + default + r'"\s*,\s*FCVAR_CHEAT\b')
    sources = (bank, (ROOT/'game/server/terror/ZombieManager.cpp').read_text(), music)
    assert sum(len(pattern.findall(src)) for src in sources) == 1, name
assert 'directorMob' not in body(music, 'float CBaseMusic::CheckZombatState(')
vision = VISION.read_text()
assert 'UpdateCachedVisionTarget();' in body(vision, 'void ZombieBotVision::Update( void )')
for sig in ('ZombieBotVision::ZombieBotVision(', 'void ZombieBotVision::Reset('):
    assert 'm_cachedVisionTarget = NULL;' in body(vision, sig)
    assert 'm_cachedVisionScanTimer.Invalidate();' in body(vision, sig)

fixture = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <map>
#include <string>
#include <vector>
using std::clamp;
#define MAX(a,b) std::max((a),(b))
struct ConVar {float n; int GetInt() const {return int(n);} float GetFloat() const {return n;} bool GetBool()const{return n!=0;}};
ConVar director_music_dynamic_mob_size{25},director_music_dynamic_mob_size_apocalypse{30},
 director_music_dynamic_mobstop_size{8},director_music_dynamic_scanmobstop_size{3},
 ZombieMobMusicSize{2},music_dynamic_attack_CI_distmax{2400},
 music_dynamic_CI_sight_decay{8},music_dynamic_gunfireslow_decay{3},music_dynamic_gunfireslow_increment{.3f},nb_blind{0};
struct CDirector {
 int difficulty=1,cap=30;
 std::map<std::string,int> values;
 std::vector<std::string> reads;
 int GetDifficulty(){return difficulty;} int GetCommonInfectedLimit(){return cap;}
 int GetScriptValue(const char* k,int d){reads.emplace_back(k);return values.count(k)?values[k]:d;}
} director,*TheDirector=&director;
struct Vector {float x=0,y=0,z=0;Vector operator-(const Vector& v)const{return {x-v.x,y-v.y,z-v.z};}float Length()const{return std::sqrt(x*x+y*y+z*z);}};
struct CNavArea { bool visible=true; bool IsPotentiallyVisible(CNavArea* a){return a&&a->visible;} } area, hidden{false};
struct IBody {enum Arousal {NEUTRAL,ALERT,INTENSE}; Arousal arousal=INTENSE;bool IsArousal(Arousal a){return arousal==a;}};
struct CBaseEntity {virtual ~CBaseEntity()=default;bool validHandle=true;};
struct EHANDLE {CBaseEntity* p=nullptr; EHANDLE()=default; EHANDLE(CBaseEntity* v):p(v){} EHANDLE& operator=(CBaseEntity* v){p=v;return *this;} CBaseEntity* Get()const{return p&&p->validHandle?p:nullptr;}};
struct CTerrorPlayer : CBaseEntity {
 CNavArea* nav=&area; int lookTests=0,sense=0; Vector position{};bool alive=true,survivor=true,ignored=false,visible=true;
 CNavArea* GetLastKnownArea(){return nav;}
 Vector GetAbsOrigin(){return position;} Vector EyePosition(){return position;}
 bool IsLookingTowards(const Vector& v,float threshold){++lookTests;assert(threshold==0);return v.x>=0;}
 bool IsAlive(){return alive;} bool IsOnASurvivorTeam(){return survivor;} int GetSenseFlags(){return sense;}
} listener;
CTerrorPlayer* ToTerrorPlayer(CBaseEntity* e){return dynamic_cast<CTerrorPlayer*>(e);}
struct Globals {int maxClients=0;float curtime=0;} globals,*gpGlobals=&globals;
std::vector<CTerrorPlayer*> clients;
CBaseEntity* UTIL_PlayerByIndex(int i){return clients.at(i-1);}
struct CountdownTimer {float deadline=-1;void Start(float v){deadline=gpGlobals->curtime+v;}bool IsElapsed(){return gpGlobals->curtime>deadline;}};
int randomCalls=0;float RandomFloat(float a,float b){++randomCalls;assert(a==1&&b==2);return 1.5f;}
struct IVision {enum {USE_FOV,DISREGARD_FOV};CBaseEntity* known=nullptr;bool IsAbleToSee(CTerrorPlayer* p,int f,void*){assert(f==USE_FOV);return p->visible;}};
struct Infected;
struct ZombieBotVision : IVision {
 using BaseClass=IVision;
 Infected* m_host=nullptr;
 EHANDLE m_cachedVisionTarget;
 CountdownTimer m_cachedVisionScanTimer;
 float GetMinRecognizeTime(){return .4f;}
 bool IsIgnored(CTerrorPlayer* p){return p->ignored;}
 void UpdateCachedVisionTarget();
 VISION_GETTER
};
struct Infected : CBaseEntity {
 bool alive=true; CNavArea* nav=&area; IBody body; ZombieBotVision vision;
 Infected(){vision.m_host=this;}
 Vector position{100,0,0};
 bool IsAlive() const {return alive;} IBody* GetBodyInterface(){return &body;}
 CNavArea* GetLastKnownArea(){return nav;} Vector EyePosition(){return position;}
 Vector GetAbsOrigin(){return position;}
 float GetRangeTo(const Vector& v){return (position-v).Length();}
 float GetRangeSquaredTo(CTerrorPlayer* p){float d=(position-p->position).Length();return d*d;}
 IVision* GetVisionInterface(){return &vision;}
};
struct EntityList {
 std::vector<CBaseEntity*> entities; int reads=0;
 CBaseEntity* FindEntityByClassname(CBaseEntity* previous,const char* name){
  ++reads; assert(std::string(name)=="infected");
  if(!previous)return entities.empty()?nullptr:entities[0];
  auto i=std::find(entities.begin(),entities.end(),previous);
  return i==entities.end()||++i==entities.end()?nullptr:*i;
 }
} gEntList;
struct CDirectorMusicBanks {
 int GetMobMusicStartSize() const;
 int ScanMobApproaching(int,CTerrorPlayer*,bool)const;
 bool ShouldContinueMobMusic(int,int)const;
 int CountApproachingMob(CTerrorPlayer*,int)const;
 float ScanMobPopulation(CTerrorPlayer*,float,int&,int&)const;
};
struct CBaseMusic {
 bool m_bZombatActive=false,m_bMobWeaponFired=false;
 int m_nApproachingMobCount=0;
 float m_flNextMobApproachScan=0,m_flMobApproachSight=0,m_flMobApproachSightEnd=0,m_flMobGunfireSlow=0,m_flMobGunfireSlowEnd=0;
 void ResetMobMusicState();
 void OnMobApproachingNear(int);
 void OnWeaponFired();
 void UpdateMobApproach(const CDirectorMusicBanks*,CTerrorPlayer*,int,float);
 void UpdateMobMusicPressure(float,float);
 void UpdateZombatActivation(const CDirectorMusicBanks*,bool,bool,int,int);
};
'''
fixture = fixture.replace('VISION_GETTER',body(VISION_HEADER.read_text(),'CBaseEntity *GetCachedMusicTarget('))
fixture += body(vision, 'void ZombieBotVision::UpdateCachedVisionTarget(')
for signature in ('int CDirectorMusicBanks::GetMobMusicStartSize(',
                  'int CDirectorMusicBanks::ScanMobApproaching(',
                  'bool CDirectorMusicBanks::ShouldContinueMobMusic(',
                  'int CDirectorMusicBanks::CountApproachingMob(',
                  'float CDirectorMusicBanks::ScanMobPopulation('):
    fixture += body(bank, signature)
for method in ('ResetMobMusicState', 'OnMobApproachingNear', 'OnWeaponFired', 'UpdateMobApproach',
               'UpdateMobMusicPressure', 'UpdateZombatActivation'):
    fixture += body(music, 'void CBaseMusic::'+method+'(')
fixture += r'''
int main(){
 CDirectorMusicBanks banks;
 Infected valid, second, neutral, dead, distant, behind, unseen, missing, excess;
 neutral.body.arousal=IBody::NEUTRAL;dead.alive=false;distant.position.x=2401;
 behind.position.x=-1;unseen.nav=&hidden;missing.nav=nullptr;
 second.position.x=2400;second.body.arousal=IBody::ALERT;
 gEntList.entities={&neutral,&dead,&distant,&behind,&unseen,&missing,&valid,&second,&excess};
 auto start=[&](int n){return banks.ScanMobApproaching(n,&listener,false)>=0;};
 auto keep=[&](int global,int local){return banks.ShouldContinueMobMusic(global,local);};
 assert(!start(25)&&gEntList.reads==0);
 assert(start(26)&&gEntList.reads==8); // two real scan hits; stop before excess
 gEntList.reads=0; director.reads.clear();
 CBaseMusic score;
 score.OnMobApproachingNear(2);score.UpdateZombatActivation(&banks,false,false,100,0);
 assert(!score.m_bZombatActive&&score.m_nApproachingMobCount==0);
 score.OnMobApproachingNear(2);score.UpdateZombatActivation(&banks,true,true,100,100);
 assert(!score.m_bZombatActive&&score.m_nApproachingMobCount==0);
 assert(director.reads.empty()&&gEntList.reads==0);
 score.UpdateZombatActivation(nullptr,true,false,100,0);assert(!score.m_bZombatActive);
 ZombieMobMusicSize.n=3;
 gEntList.entities.pop_back();assert(!start(26));
 ZombieMobMusicSize.n=2;
 music_dynamic_attack_CI_distmax.n=2399;assert(!start(26));
 music_dynamic_attack_CI_distmax.n=2400;assert(start(26));
 listener.nav=nullptr;assert(!start(26));listener.nav=&area;
 director_music_dynamic_mob_size.n=40;assert(!start(40));assert(start(41));
 director.values["MusicDynamicMobSpawnSize"]=12;assert(!start(12));assert(start(13));
 director.values.clear();director.difficulty=4;director.cap=28;
 assert(!start(28));assert(start(29));director.difficulty=1;
 // Native population counters: independent of approach NAV/FOV gates.
 CBaseEntity target;
 valid.vision.m_cachedVisionTarget=behind.vision.m_cachedVisionTarget=unseen.vision.m_cachedVisionTarget=&target;
 distant.vision.m_cachedVisionTarget=excess.vision.m_cachedVisionTarget=&target;
 missing.vision.known=&target; // generic known threat must not count
 excess.position.x=2400;
 gEntList.entities.push_back(&excess);
 int global=-1,targeted=-1;
 float nearby=banks.ScanMobPopulation(&listener,50,global,targeted);
 assert(global==6&&targeted==3&&std::abs(nearby-.98f)<.001f);
 target.validHandle=false;
 banks.ScanMobPopulation(&listener,50,global,targeted);assert(global==6&&targeted==0);
 target.validHandle=true;
 assert(banks.ScanMobApproaching(0,&listener,true)==3);
 director.values["MusicDynamicMobScanStopSize"]=4;
 assert(banks.ScanMobApproaching(0,&listener,true)==3);director.values.clear();
 // Callback scheduling and per-listener isolation.
 director_music_dynamic_mob_size.n=25;
 score.ResetMobMusicState();CBaseMusic other;
 score.UpdateMobApproach(&banks,&listener,26,0);
 assert(score.m_nApproachingMobCount==2&&score.m_flNextMobApproachScan==.1f);
 score.UpdateMobMusicPressure(0,0);score.UpdateZombatActivation(&banks,true,false,26,3);
 assert(score.m_bZombatActive&&score.m_flMobApproachSight==1&&other.m_nApproachingMobCount==0);
 gEntList.entities.clear();gEntList.reads=0;
 score.UpdateMobApproach(&banks,&listener,0,.05f);assert(gEntList.reads==0&&score.m_nApproachingMobCount==2);
 score.UpdateMobApproach(&banks,&listener,0,.1f);assert(score.m_nApproachingMobCount==0&&score.m_flNextMobApproachScan==1.1f);
 score.UpdateMobMusicPressure(.1f,0);assert(std::abs(score.m_flMobApproachSight-.9875f)<.001f);
 score.UpdateZombatActivation(&banks,true,false,8,3);assert(!score.m_bZombatActive);
 score.ResetMobMusicState();score.OnWeaponFired();score.OnWeaponFired();
 score.UpdateMobMusicPressure(10,2);assert(std::abs(score.m_flMobGunfireSlow-.6f)<.001f&&!score.m_bMobWeaponFired);
 score.UpdateMobMusicPressure(10.9f,2);assert(std::abs(score.m_flMobGunfireSlow-.3f)<.001f);
 score.OnMobApproachingNear(1);score.UpdateZombatActivation(&banks,true,false,26,0);assert(score.m_bZombatActive);
 score.OnMobApproachingNear(0);score.UpdateMobMusicPressure(13,0);
 director.reads.clear();score.UpdateZombatActivation(&banks,true,false,26,0);
 assert(!score.m_bZombatActive&&director.reads.empty());
 score.OnWeaponFired();score.ResetMobMusicState();assert(!score.m_bMobWeaponFired&&score.m_flNextMobApproachScan==0&&score.m_flMobGunfireSlowEnd==0);
 director.reads.clear();gEntList.reads=0;
 assert(keep(9,0)&&director.reads.size()==1&&director.reads[0]=="MusicDynamicMobStopSize");
 director.reads.clear();
 assert(!keep(8,3)&&director.reads.size()==2&&director.reads[1]=="MusicDynamicMobScanStopSize");
 assert(keep(8,4)&&gEntList.reads==0);
 director_music_dynamic_mobstop_size.n=4;director_music_dynamic_scanmobstop_size.n=1;
 assert(keep(5,0));assert(!keep(4,1));assert(keep(4,2));
 director.values["MusicDynamicMobStopSize"]=12;director.values["MusicDynamicMobScanStopSize"]=5;
 assert(!keep(12,5));assert(keep(12,6));assert(keep(13,0));
 // Run actual cached producer: tie order, distance boundary, independent
 // generic known threat, blind/sense gates, strict expiry and EHANDLE lifetime.
 Infected scanner; scanner.position={0,0,0};scanner.body.arousal=IBody::NEUTRAL;
 CTerrorPlayer first,tie,near,far,ignored;
 first.position.x=tie.position.x=300;near.position.x=199;far.position.x=200;
 near.nav=far.nav=&hidden;ignored.position.x=1;ignored.ignored=true;
 clients={&first,&tie,&far,&near,&ignored};gpGlobals->maxClients=(int)clients.size();
 scanner.vision.known=&ignored;
 scanner.vision.UpdateCachedVisionTarget();assert(scanner.vision.GetCachedMusicTarget()==&near&&randomCalls==0);
 gpGlobals->curtime=.2f;near.visible=false;
 scanner.vision.UpdateCachedVisionTarget();assert(scanner.vision.GetCachedMusicTarget()==&near);
 gpGlobals->curtime=.21f;scanner.vision.UpdateCachedVisionTarget();assert(scanner.vision.GetCachedMusicTarget()==&first);
 first.sense=1;first.visible=false;gpGlobals->curtime=2;
 scanner.vision.UpdateCachedVisionTarget();assert(scanner.vision.GetCachedMusicTarget()==&first);
 first.sense=0;nb_blind.n=1;scanner.vision.UpdateCachedVisionTarget();assert(scanner.vision.GetCachedMusicTarget()==&first);
 nb_blind.n=0;scanner.body.arousal=IBody::INTENSE;scanner.vision.UpdateCachedVisionTarget();
 assert(scanner.vision.GetCachedMusicTarget()==&tie&&randomCalls==1&&scanner.vision.m_cachedVisionScanTimer.deadline==3.5f);
 tie.validHandle=false;assert(scanner.vision.GetCachedMusicTarget()==nullptr);
 tie.alive=false;gpGlobals->curtime=4;scanner.vision.UpdateCachedVisionTarget();
 assert(scanner.vision.GetCachedMusicTarget()==nullptr);
 far.nav=nullptr;gpGlobals->curtime=6;scanner.vision.UpdateCachedVisionTarget();
 assert(scanner.vision.GetCachedMusicTarget()==&far);
 TheDirector=nullptr;assert(!start(100));assert(!keep(100,100));
}
'''
with tempfile.TemporaryDirectory(prefix='native_mob_music_', dir=ROOT/'porting/tests') as folder:
    p = Path(folder)
    (p/'test.cpp').write_text(fixture)
    (p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /std:c++17 /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    result = subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,capture_output=True,text=True)
    print(result.stdout+result.stderr)
    assert result.returncode == 0
print('PASS: retail constructors, start/stop counters, listener callback cadence, pressure and cleanup')
