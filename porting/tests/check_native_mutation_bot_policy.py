"""Retail binary/source integration checks, no build or game launch."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
BOTS = ROOT / "game/server/terror/InfectedBot"
SURVIVOR = ROOT / "game/server/terror/SurvivorBot"
elf = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so").read_bytes()
win = Path("C:/ReverseEngineering/L4D2/Steam_Win32_20261127/export/server.dll.txt").read_text(errors="replace")

def native(name):
    a = win.index("----- FUN_"+name+" @")
    return win[a:win.index("----- ",a+6)]

def calls_to(addr, target):
    return any(elf[i] == 0xe8 and i+5+struct.unpack_from("<i",elf,i+1)[0] == target for i in range(addr,addr+64))

# Six retail initial factories branch through the challenge assault getter.
for addr in (0xa63d10,0xa7bc50,0xa8f300,0xaa4bd0,0xab6460,0xac93e0):
    assert calls_to(addr,0x862c90), hex(addr)
assert "cm_ShouldEscortHumanPlayers" in native("10275ac0")
assert "FUN_10275ac0()" in native("1038d370")
assert "cm_SpecialsRetreatToCover" in native("10275b20")
assert "FUN_1025c470()" in native("10425ee0")
assert "SpecialInfectedAssault" in native("10275b50")

entry = (BOTS/"scripted_special_assault.h").read_text()
assert "me->IsScriptedSpecialAssault()" in entry
assert "return new ScriptedSpecialAssault<Bot, NormalBehavior>( assaultName, requiresAbility )" in entry
assert "return new NormalBehavior" in entry
assert "class ScriptedSpecialAssault : public NormalBehavior" in entry
assert "m_approachWindow" not in entry and "ChangeTo(" not in entry
for bot in ("boomer","smoker","hunter","charger","jockey","spitter"):
    intention = (BOTS/(bot+"_intention.cpp")).read_text()
    assert intention.count("CreateSpecialInfectedInitialAction<") == 2
    action = (BOTS/"behavior"/(bot+"_behavior.cpp")).read_text()
    assert "ShouldStartScriptedRetreatToCover(" in action
    assert "SuspendFor( new ScriptedSpecialRetreat<" in action
boss = (BOTS/"boss_zombie_player_bot.cpp").read_text()
assert "mode->SpecialInfectedAssault()" in boss and "mode->SpecialsRetreatToCover()" in boss
retreat = boss.split("bool BossZombiePlayerBot::ShouldStartScriptedRetreatToCover(",1)[1].split("void BossZombiePlayerBot::UpdateCombat",1)[0]
for gate in ("IsScriptedRetreatToCover()", "IsGhost()", "IsTraversingPathLink()", "ability->IsActive()", "ability->HasAbilityTarget()", "ability->IsAbilityReadyToFire()", "IsLineOfSightClearToEntity("):
    assert gate in retreat
assert "return true;" in retreat
assert boss.index("if ( !safe )") < boss.index("if ( bot->IsScriptedRetreatToCover() )")
assert "!IsScriptedSpecialAssault() || IsScriptedRetreatToCover()" in boss
survivor = (SURVIVOR/"survivor_bot.cpp").read_text()
assert "mode->ShouldEscortHumanPlayers()" in survivor
stay = (SURVIVOR/"behavior/survivor_legs_stay_close.cpp").read_text()
assert "m_escortOnly && !forceEscort" in stay and "!forceEscort && !me->IsHurrying()" in stay
move = (SURVIVOR/"behavior/survivor_legs_move_on.cpp").read_text()
assert "new SurvivorLegsStayClose( true )" in move
assert move.index("GetFinaleEscapeState() == 2") < move.index("ShouldForceEscortHumanPlayers()")
# RTTI constructor writes and the actual Update slots establish persistent
# assault identities. The transition code writes SUSPEND_FOR (=2).
for ctor, vt, update in ((0xa553d0,0xd1c9a8,0xa554f0),
                         (0xa6ca00,0xd1fd48,0xa6d000),
                         (0xa809e0,0xd21f08,0xa80b00),
                         (0xa95c10,0xd24008,0xa947f0),
                         (0xaa92c0,0xd25fa8,0xaa93e0),
                         (0xabde10,0xd28168,0xabdf40)):
    assert struct.pack("<I",vt) in elf[ctor:ctor+0x100]
    assert struct.unpack_from("<I",elf,vt+0xb4)[0] == update
for at in (0xa560e6,0xa81c58,0xa6e432,0xa955c0,0xaa9e09):
    assert elf[at:at+6] == bytes.fromhex("c70002000000"), hex(at)
for bot in ("boomer","hunter","charger","smoker"):
    action = (BOTS/"behavior"/(bot+"_behavior.cpp")).read_text()
    cls = bot.capitalize()
    assert f'FStrEq( GetName(), "{cls}Assault" )' in action
    assert action.index('SuspendFor( new '+{"boomer":"BoomerVomit", "hunter":"HunterLungeAtVictim", "charger":"ChargerChargeAtVictim", "smoker":"SmokerTongueVictim"}[bot]) < action.index(f'FStrEq( GetName(), "{cls}Assault" )')
assert struct.unpack_from("<I",elf,0xd1d4e8+0xb4)[0] == 0xa64760
assert struct.unpack_from("<f",elf,0xbea9c4)[0] == 3.0
for at, label in ((0xd1d470,b"Stuck!"),(0xd1d454,b"Reached opportunistic cover"), (0xd1d445,b"Path not valid"),(0xd1d477,b"Victim is close, attack!")):
    assert elf[at:at+len(label)+1] == label+b"\0"
assert elf[0xa64894:0xa6489a] == bytes.fromhex("c70601000000")
assert struct.unpack_from("<I",elf,0xcfdd08+0xb4)[0] == 0x94d390
assert struct.unpack_from("<I",elf,0xcfd4e8+0xb4)[0] == 0x94e710
assert struct.unpack_from("<f",elf,0xbfb210)[0] == 1.5
assert elf[0x94d793:0x94d799] == bytes.fromhex("c70702000000")
assert struct.pack("<I",0xcfd4e8) in elf[0x94d671:0x94d79c]
retreat_action = (BOTS/"scripted_special_retreat.h").read_text()
assert "GetStuckDuration() > 3.0f" in retreat_action
boomer_retreat = retreat_action.split("ActionResult<Bot> UpdateBoomer( Bot *me )",1)[1]
assert boomer_retreat.index("UpdateScriptedBoomerRetreatPath()") < boomer_retreat.index("GetStuckDuration()") < boomer_retreat.index("HasScriptedRetreatCover()") < boomer_retreat.index("Victim is close, attack!")
assert "m_inCover = true;" in retreat_action and "Path not valid" in retreat_action
assert "ShouldStartEscortRegroup( closestRange, escortRange )" in stay
assert 'new SurvivorLegsRegroup( closest, escortRange )' in stay
regroup = (SURVIVOR/"behavior/survivor_legs_regroup.cpp").read_text()
assert "m_hHuman.Get()" in regroup and "NavAreaTravelDistance( start, goal, cost )" in regroup
assert "m_path.Update( me, human, cost )" in regroup and "furthestDist" in regroup

# Exact additional native lifecycle evidence.
assert elf[0xa55626:0xa5562c] == bytes.fromhex("c70003000000")
assert elf[0xa80c36:0xa80c3c] == bytes.fromhex("c70003000000")
assert elf[0xaa9506:0xaa950c] == bytes.fromhex("c70003000000")
assert elf[0xa95188:0xa9518e] == bytes.fromhex("c70003000000")
assert b"Exposed while hiding!\0" in elf[0xd1d23b:0xd1d251]
assert b"Hiding time is up\0" in elf[0xd1d251:0xd1d270]
assert elf[0xa6445b:0xa6446a] == bytes.fromhex("c74424040000c040c7042400008040")
assert 'FUN_10425ee0()' in native("104304d0")
assert 'FUN_10425ee0()' in native("104301b0")
assert "SurvivorBotHasRegroupedWithTeam" in native("103be740")
assert "SurvivorBotRegroupWithTeam" in win
assert "m_path.Update( me, human, cost )" in regroup
assert "ShouldFinishEscortRegroup(" in regroup
assert "IsBetterRegroupRoute(" in regroup
assert "SpeakIfAllowed( \"SurvivorBotRegroupWithTeam\" )" in regroup

# Execute the real production headers against minimal SDK stand-ins. No game
# objects, game binaries, build system or game process are touched. The fake
# world supplies observations; transitions are evaluated by production code.
import subprocess
import tempfile
import shutil
compiler = shutil.which("clang++")
assert compiler, "clang++ is needed for the standalone production-header fixture"
with tempfile.TemporaryDirectory(prefix="l4d2-bot-fixture-") as folder:
    temp = Path(folder)
    for name in ("NextBot/NextBotBehavior.h", "NextBot/NextBotVisionInterface.h", "Abilities/BaseAbility.h"):
        stub = temp/name; stub.parent.mkdir(parents=True, exist_ok=True); stub.write_text("// supplied by fixture\n")
    fixture = temp/"fixture.cpp"
    fixture.write_text(r"""
#define OVERRIDE override
extern "C" int _fltused = 0;
alignas(16) static char pool[16384];
static unsigned used;
void *operator new(decltype(sizeof(0)) n) { void *p=pool+used; used += (unsigned(n)+15)&~15u; return p; }
void operator delete(void *) noexcept {}
void operator delete(void *, decltype(sizeof(0))) noexcept {}
template<class B> class Action;
template<class B> struct ActionResult { int type; Action<B>* next; const char* reason; };
template<class B> class Action {
public:
    virtual const char* GetName() const {return "Action";}
    virtual ActionResult<B> OnStart(B*,Action<B>*) {return Continue();}
    virtual ActionResult<B> Update(B*,float) {return Continue();}
    virtual void OnEnd(B*,Action<B>*) {}
    ActionResult<B> Continue() {return {0,nullptr,nullptr};}
    ActionResult<B> Done(const char* why=nullptr) {return {3,nullptr,why};}
    ActionResult<B> ChangeTo(Action<B>* n,const char* why) {return {1,n,why};}
};
static float now, sampleMin, sampleMax;
float RandomFloat(float a,float b) {sampleMin=a; sampleMax=b; return (a+b)*0.5f;}
struct CountdownTimer {float end; void Start(float d){end=now+d;} bool IsElapsed(){return now>=end;}};
struct CTerrorPlayer {};
struct CBaseAbility {bool active=false,target=false,ready=false; bool IsActive(){return active;} bool HasAbilityTarget(){return target;} bool IsAbilityReadyToFire(){return ready;}};
struct Loco {bool stuck=false; float duration=0; bool climbing=false; int stops=0; bool IsStuck(){return stuck;} float GetStuckDuration(){return duration;} bool IsClimbingOrJumping(){return climbing;} void Stop(){++stops;}};
struct Vision {bool visible=true; bool IsLineOfSightClearToEntity(CTerrorPlayer*){return visible;}};
enum { ZOMBIE_CLASS_BOOMER=2 };
struct Bot {
    bool assault=true,forced=true,abilityExists=true,cover=false,path=true,alive=true,ghost=false,link=false;
    int cls=ZOMBIE_CLASS_BOOMER, updates=0, invalidations=0, pathUpdates=0;
    float distance=10;
    CTerrorPlayer victim; CBaseAbility ability; Loco loco; Vision vision;
    bool IsScriptedSpecialAssault(){return assault;} bool IsScriptedRetreatToCover(){return forced;}
    CBaseAbility* GetCustomAbility(){return abilityExists?&ability:nullptr;}
    bool IsAlive(){return alive;} bool IsGhost(){return ghost;} bool IsStunned(){return false;} bool IsStaggering(){return false;} bool IsGettingUp(){return false;} bool IsDominatedBySpecialInfected(){return false;} bool IsTraversingPathLink(){return link;}
    int GetZombieClass(){return cls;} bool HasScriptedRetreatCover(){return cover;} bool RetreatFromSurvivors(){return path;}
    void InvalidateNavigation(){++invalidations;} bool StartScriptedBoomerRetreatPath(){return path;} bool UpdateScriptedBoomerRetreatPath(){++pathUpdates;return path;}
    Loco* GetLocomotionInterface(){return &loco;} Vision* GetVisionInterface(){return &vision;} CTerrorPlayer* SelectVictim(){return &victim;} float GetRangeTo(CTerrorPlayer*){return distance;}
};
template<int N> struct Normal : Action<Bot> {const char* GetName() const override {return "Normal";} ActionResult<Bot> Update(Bot*b,float) override {++b->updates;return this->Continue();}};
#include "scripted_special_assault.h"
#include "scripted_special_retreat.h"
#include "survivor_legs_regroup_policy.h"
static bool eq(const char*a,const char*b){if(!a||!b)return a==b;while(*a&&*a==*b){++a;++b;}return *a==*b;}
template<int N> bool factory(bool required){Bot b; auto* a=CreateSpecialInfectedInitialAction<Bot,Normal<N>>(&b,"Assault",required); if(!eq(a->GetName(),"Assault"))return false; for(int i=0;i<30;++i) if(a->Update(&b,1).type!=0)return false; if(b.updates!=30)return false; b.abilityExists=false; if(a->Update(&b,1).type!=(required?3:0))return false; b.assault=false; auto* normal=CreateSpecialInfectedInitialAction<Bot,Normal<N>>(&b,"Assault",required); return eq(normal->GetName(),"Normal")&&normal->Update(&b,1).type==0;}
extern "C" int fixture(){
    if(!factory<0>(true)||!factory<1>(false)||!factory<2>(true)||!factory<3>(true)||!factory<4>(true)||!factory<5>(false))return 1;
    Bot b; ScriptedSpecialRetreat<Bot> retreat;
    b.path=false; if(retreat.OnStart(&b,nullptr).type!=3)return 2;
    b.path=true; if(retreat.OnStart(&b,nullptr).type!=0)return 3;
    b.cover=true;b.path=false; if(!eq(retreat.Update(&b,0).reason,"Path not valid"))return 4;
    b.path=true;b.cover=false;b.loco.stuck=true;b.loco.duration=3; if(retreat.Update(&b,0).type!=0)return 5;
    b.loco.duration=3.01f; if(!eq(retreat.Update(&b,0).reason,"Stuck!"))return 6;
    b.loco.stuck=false;b.forced=true; if(retreat.Update(&b,0).type!=0)return 7;
    b.forced=false; if(!eq(retreat.Update(&b,0).reason,"Victim is close, attack!"))return 8;
    b.cover=true; auto change=retreat.Update(&b,0); if(change.type!=1||!eq(change.next->GetName(),"BoomerHide"))return 9;
    now=0; change.next->OnStart(&b,&retreat); if(sampleMin!=4||sampleMax!=6)return 10;
    now=4.99f; if(change.next->Update(&b,0).type!=0)return 11;
    now=5; b.forced=true;b.ability.ready=true; if(change.next->Update(&b,0).type!=0)return 12;
    b.cover=false; if(!eq(change.next->Update(&b,0).reason,"Exposed while hiding!"))return 13;
    b.cover=true;b.forced=false;if(!eq(change.next->Update(&b,0).reason,"Hiding time is up"))return 14;
    if(ShouldStartEscortRegroup(300,200)||!ShouldStartEscortRegroup(300.1f,200))return 15;
    if(ShouldFinishEscortRegroup(200,200,true,false)||!ShouldFinishEscortRegroup(199,200,true,false)||ShouldFinishEscortRegroup(199,200,false,false)||ShouldFinishEscortRegroup(199,200,true,true))return 16;
    if(IsBetterRegroupRoute(-1,500)||IsBetterRegroupRoute(500,500)||!IsBetterRegroupRoute(400,500))return 17;
    return 0;
}
""",encoding="ascii")
    exe = temp/"fixture.exe"
    subprocess.run([compiler,"-std=c++17","-O1","-fno-exceptions","-fno-rtti","-fno-stack-protector","-nostdlib","-fuse-ld=lld","-Wl,/entry:fixture,/subsystem:console","-I",str(temp),"-I",str(BOTS),"-I",str(SURVIVOR/"behavior"),str(fixture),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print("PASS: native disassembly/source evidence plus executable production assault, Boomer retreat/hide and regroup policy fixture; engine runtime unverified.")
