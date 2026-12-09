"""Exercise the production portrait painter and intro animation path with isolated C++ doubles."""
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def function(path, signature):
    text = (ROOT / path).read_text(encoding="latin1")
    start = text.index(signature)
    end = text.index("{", start) + 1
    depth = 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


materials = ROOT.parent / "game/left4dead3/materials/vgui/hud"
for folder in (materials / "l4d1", materials / "l4d1_source/materials/vgui"):
    for name in ("namvet", "teenangst", "biker", "manager"):
        data = (folder / f"s_panel_{name}_incap.vtf").read_bytes()
        assert data[:4] == b"VTF\0"
        assert struct.unpack_from("<HH", data, 16) == (256, 256)
print("PASS: all eight deployed classic incap VTF headers are 256x256")

portrait = function("game/client/terror/TerrorControlResource.h", "void PaintBackground() OVERRIDE")
resolve_portrait = function("game/client/terror/TerrorControlResource.h", "inline const char *GetTerrorHudPortrait(")
intro = function("game/shared/terror/terrorplayeranimstate.cpp",
                 "bool CTerrorPlayerAnimState::UpdateIntroSequence()")

fixture = r'''
#include <assert.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#define OVERRIDE
#define ARRAYSIZE(x) (sizeof(x)/sizeof(x[0]))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define Q_stricmp strcmp
#define Q_strnicmp strncmp
#define Q_stristr strstr
#define FStrEq(a,b) (!strcmp(a,b))
#define MAX_PATH 260
#define Q_snprintf snprintf
int RoundFloatToInt(float x){return int(roundf(x));}
struct Cvar {int value=1;int GetInt(){return value;}} ui_style_l4d;
bool compact=false;
bool UseTerrorClassicSurvivorCards(){return ui_style_l4d.GetInt()==1 && !compact;}
struct FileSystem {
 bool present=true;int queries=0;
 char last[MAX_PATH]={};
 bool FileExists(const char* path,const char* search){
  assert(!strcmp(search,"GAME"));++queries;snprintf(last,sizeof(last),"%s",path);
  assert(!strncmp(path,"materials/vgui/hud/l4d1/s_panel_",31));
  assert(strstr(path,"_incap.vmt"));return present;
 }
} files,*filesystem=&files;
RESOLVE_PORTRAIT
struct IMaterial {int w=256,h=256;int GetMappingWidth(){return w;}int GetMappingHeight(){return h;}};
struct Surface {IMaterial mat;IMaterial* DrawGetTextureMaterial(int){return &mat;}} surface, *g_pMatSystemSurface=&surface;
namespace vgui {
using HTexture=int;
using HScheme=int;
struct SchemeManager {
 int numerator=1,denominator=1;
 int GetProportionalScaledValueEx(HScheme scheme,int value){assert(scheme==1);return value*numerator/denominator;}
};
SchemeManager schemes;
SchemeManager* scheme(){return &schemes;}
struct Panel {
 int x=0,y=0;
 Panel* health=nullptr;
 Panel* FindChildByName(const char* name,bool recurse){assert(!recurse);assert(!strcmp(name,"Health"));return health;}
 void GetPos(int& a,int& b){a=x;b=y;}
};
struct IImage {
 int w=256,h=128,x=0,y=0,pw=0,ph=0,px=0,py=0,paints=0;
 void GetSize(int& a,int& b){a=w;b=h;}
 void GetContentSize(int& a,int& b){GetSize(a,b);}
 HTexture GetID(){return 1;}
 void SetColor(int){}
 void SetSize(int a,int b){w=a;h=b;}
 void SetPos(int a,int b){x=a;y=b;}
 void Paint(){pw=w;ph=h;px=x;py=y;++paints;}
};
}
struct Base {
 int basePaints=0;
 void PaintBackground(){++basePaints;}
};
struct Portrait:Base {
 using BaseClass=Base;
 vgui::IImage image;
 const char* name="s_panel_namvet_incap";
 const char* control="BackgroundImage";
 int w=150,h=75,clipW=150,clipH=75;
 vgui::Panel parent,health;
 int x=26,y=17;
 Portrait(){parent.health=&health;health.x=26;health.y=68;}
 vgui::HScheme GetScheme(){return 1;}
 vgui::Panel* GetParent(){return &parent;}
 void GetPos(int& a,int& b){a=x;b=y;}
 const char* GetImageName(){return name;}
 const char* GetName(){return control;}
 bool GetShouldScaleImage(){return true;}
 vgui::IImage* GetImage(){return &image;}
 void LocalToScreen(int&,int&){}
 void GetClipRect(int& l,int& u,int& r,int& b){l=u=0;r=clipW;b=clipH;}
 int GetWide(){return w;}int GetTall(){return h;}
 int GetDrawColor(){return 0;}
 PORTRAIT
};
enum Activity {ACT_INVALID=-1,ACT_IDLE,ACT_IDLE_PISTOL,ACT_IDLE_RIFLE,ACT_OTHER};
enum {TEAM_L4D1_SURVIVOR=4,TEAM_SURVIVOR=2,FL_FROZEN=64};
struct QAngle {float x=0,y=0,z=0;};
struct ClientClass {const char* m_pNetworkName="CSurvivorPosition";};
struct CBaseEntity {
 QAngle angle; ClientClass cls;
 const char* classname="info_survivor_position";
 QAngle GetAbsAngles(){return angle;}
 ClientClass* GetClientClass(){return &cls;}
};
bool FClassnameIs(CBaseEntity* p,const char* name){return !strcmp(p->classname,name);}
struct CStudioHdr {bool valid[5]={false,true,true,true,true};};
bool IsTerrorBodySequence(CStudioHdr* s,int seq){return s&&seq>=0&&seq<5&&s->valid[seq];}
struct CTerrorPlayer:CBaseEntity {
 int team=TEAM_L4D1_SURVIVOR,flags=FL_FROZEN,intro=-1,seq=3;
 bool alive=true; CStudioHdr studio; CBaseEntity* parent=nullptr;
 Activity activities[5]={ACT_INVALID,ACT_IDLE_PISTOL,ACT_IDLE_RIFLE,ACT_OTHER,ACT_OTHER};
 float cycle=.35f,rate=1;int resets=0;
 int GetTeamNumber(){return team;}int GetFlags(){return flags;}
 int GetSurvivorIntroSequence(){return intro;}
 bool IsSurvivor(){return true;}bool IsAlive(){return alive;}
 CStudioHdr* GetModelPtr(){return &studio;}
 CBaseEntity* GetMoveParent(){return parent;}
 CBaseEntity* GetPositionEntity(){return parent;}
 int GetSequence(){return seq;}
 Activity GetSequenceActivity(int s){return activities[s];}
 void SetSequence(int s){seq=s;}void SetCycle(float c){cycle=c;}float GetCycle(){return cycle;}
 void ResetSequenceInfo(){++resets;}
 void SetAbsAngles(QAngle a){angle=a;}
 void SetPoseParameter(int,float){}
 void SetPlaybackRate(float r){rate=r;}
};
struct Rules {bool IsInIntro(){return false;}} rules;
Rules* TerrorGameRules(){return &rules;}
struct CTerrorPlayerAnimState {
 CTerrorPlayer p;
 bool m_bPlayingSurvivorIntroSequence=false;
 int m_nSpecificMainSequence=-1,starts=0,clears=0,choices=0,fallback=1;
 QAngle m_angRender;
 float m_flCurrentFeetYaw=0,m_flGoalFeetYaw=0,m_flEyeYaw=0,m_flEyePitch=0,m_flHeadPitch=0,m_flHeadYaw=0;
 int m_iHeadPitchPoseParameter=-1,m_iHeadYawPoseParameter=-1,m_iBodyPitchPoseParameter=-1,
     m_iBodyYawPoseParameter=-1,m_iMoveXPoseParameter=-1,m_iMoveYPoseParameter=-1;
 CTerrorPlayer* GetTerrorPlayer(){return &p;}
 Activity GetIdleActivity(){return ACT_IDLE_RIFLE;}
 int SelectValidSurvivorSequence(Activity,const Activity*,int){++choices;return fallback;}
 void ClearSpecificSequence(){m_nSpecificMainSequence=-1;++clears;p.cycle=0;}
 void StartSpecificMainSequence(Activity,int s,bool){m_nSpecificMainSequence=s;++starts;p.cycle=0;}
 void CacheSurvivorPoseParameters(CStudioHdr*){}
 bool UpdateIntroSequence();
};
INTRO
int main(){
 Portrait p;p.PaintBackground();
 assert(p.image.paints==1 && p.image.pw==p.image.ph && p.image.pw==114);
 assert(p.image.w==256 && p.image.h==128);
 Portrait square;square.w=square.h=square.clipW=square.clipH=96;
 square.PaintBackground();assert(square.basePaints==1);
 surface.mat.h=128;square.PaintBackground();
 assert(square.basePaints==1 && square.image.pw==96 && square.image.ph==48);
 ui_style_l4d.value=2;p.PaintBackground();assert(p.basePaints==1 && p.image.paints==1);
 ui_style_l4d.value=1;p.name="s_panel_namvet";p.PaintBackground();assert(p.basePaints==2);
 // The authored path now deliberately draws the native 96-unit canvas,
 // instead of delegating to ImagePanel, so it cannot stretch to the clip.
 Portrait authored;authored.control="Incapacitated";authored.name="hud/l4d1/s_panel_namvet_incap";
 surface.mat.w=surface.mat.h=256;authored.PaintBackground();
 assert(authored.basePaints==0 && authored.image.paints==1);
 assert(authored.image.pw==96 && authored.image.ph==96 && authored.image.px==0 && authored.image.py==0);
 assert(authored.image.w==256 && authored.image.h==128 && authored.image.x==0 && authored.image.y==0);
 vgui::schemes.numerator=3;vgui::schemes.denominator=2;authored.PaintBackground();
 assert(authored.image.pw==144 && authored.image.ph==144 && authored.image.py==0);
 vgui::schemes.numerator=vgui::schemes.denominator=1;
 puts("PASS: live material dimensions, clipped classic card, square layout, non-square art, L4D2 and normal bypass");

 const char* crosscast[]={"gambler","producer","coach","mechanic"};
 for(const char* cast:crosscast){
  char input[MAX_PATH],expected[MAX_PATH];
  snprintf(input,sizeof(input),"s_panel_%s_incap",cast);
  files.present=true;snprintf(expected,sizeof(expected),"hud/l4d1/%s",input);
  assert(!strcmp(GetTerrorHudPortrait(input),expected));
  Portrait converted;converted.control="Incapacitated";converted.name=GetTerrorHudPortrait(input);
  surface.mat.w=surface.mat.h=256;converted.PaintBackground();
  assert(converted.basePaints==0 && converted.image.paints==1 && converted.image.pw==96 && converted.image.ph==96);
  files.present=false;snprintf(expected,sizeof(expected),"hud/l4d2/s_panel_%s",cast);
  const char* fallback=GetTerrorHudPortrait(input);assert(!strcmp(fallback,expected));
  snprintf(expected,sizeof(expected),"materials/vgui/hud/l4d1/%s.vmt",input);
  assert(!strcmp(files.last,expected));
  Portrait missing;missing.control="Incapacitated";missing.name=fallback;surface.mat.w=surface.mat.h=64;
  missing.PaintBackground();
  assert(missing.basePaints==0 && missing.image.paints==1);
  assert(missing.image.pw==51 && missing.image.ph==51 && missing.image.px==23 && missing.image.py==0);
  assert(missing.y+missing.image.py+missing.image.ph==missing.health.y);
  assert(missing.image.w==256 && missing.image.h==128);
  missing.y=4;missing.health.y=52;missing.PaintBackground();
  assert(missing.image.pw==48 && missing.image.ph==48 && missing.image.px==24 && missing.image.py==0);
  assert(missing.y+missing.image.py+missing.image.ph==missing.health.y);
  int queries=files.queries;compact=true;snprintf(expected,sizeof(expected),"hud/l4d2/%s",input);
  assert(!strcmp(GetTerrorHudPortrait(input),expected) && files.queries==queries);
  compact=false;ui_style_l4d.value=2;
  assert(!strcmp(GetTerrorHudPortrait(input),expected) && files.queries==queries);
  assert(!strcmp(GetTerrorHudPortrait("s_panel_namvet_incap"),"hud/l4d2/s_panel_namvet_incap"));
  ui_style_l4d.value=1;
 }
 puts("PASS: all four cross-cast materials and missing-material head fallback above local/team health; compact and reverse style mapping");

 CBaseEntity marker;marker.angle.y=123;
 CTerrorPlayerAnimState a;a.p.parent=&marker;
 assert(a.UpdateIntroSequence()&&a.p.seq==1&&a.p.rate==1&&a.m_angRender.y==123);
 a.p.cycle=.45f;
 for(int i=0;i<100;i++){
  a.p.angle.y=float(i);assert(a.UpdateIntroSequence());
  assert(a.m_angRender.y==123&&a.m_flCurrentFeetYaw==123&&a.p.cycle==.45f);
 }
 assert(a.starts==1&&a.choices==1);
 a.p.intro=4;assert(a.UpdateIntroSequence()&&a.p.seq==4&&a.starts==2);
 a.p.intro=-1;a.fallback=-1;a.p.cycle=.73f;
 for(int i=0;i<100;i++){assert(a.UpdateIntroSequence());assert(a.p.seq==4&&a.p.rate==0&&a.p.cycle==.73f);}
 assert(a.clears==1);
 a.p.flags=0;a.p.parent=nullptr;assert(!a.UpdateIntroSequence());
 CTerrorPlayerAnimState b;b.p.parent=&marker;b.p.team=TEAM_SURVIVOR;assert(!b.UpdateIntroSequence());
 b.p.team=TEAM_L4D1_SURVIVOR;b.p.parent=nullptr;assert(!b.UpdateIntroSequence());
 puts("PASS: 100 stable fallback ticks, authored sequence, missing idle pose hold, release, ordinary survivors and free support excluded");
}
'''.replace("RESOLVE_PORTRAIT", resolve_portrait).replace("\n PORTRAIT\n", "\n " + portrait + "\n").replace("\nINTRO\n", "\n" + intro + "\n")

with tempfile.TemporaryDirectory(prefix="classic_incap_passing_") as folder:
    src = Path(folder) / "check.cpp"
    exe = Path(folder) / "check.exe"
    src.write_text(fixture, encoding="utf-8")
    for flags in ([], ["-DCLIENT_DLL"]):
        subprocess.run(["clang++", "-std=c++17", *flags, str(src), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
