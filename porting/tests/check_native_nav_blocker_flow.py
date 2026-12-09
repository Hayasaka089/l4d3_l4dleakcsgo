"""Focused retail nav-blocker contract audit; no game deployment."""
from pathlib import Path
import re, struct, hashlib, json
import subprocess, tempfile
ROOT=Path(__file__).resolve().parents[2]
SERVER=ROOT/"game/server"
def read(p): return (SERVER/p).read_bytes().decode("latin1")
def body(s, marker):
    pos=s.index("{",s.index(marker)); depth=1; end=pos+1
    while depth:
        depth+=(s[end]=="{")-(s[end]=="}"); end+=1
    return s[pos:end]
retail=Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so").read_bytes()
assert hashlib.sha256(retail).hexdigest()=="0e086593d3357cc68f28e3f8e2de34bc0ecf6436a3922605201b3608541e899d"
assert b"affectsFlow\0" in retail and b"nav_blockers_can_affect_flow\0" in retail
assert b"\x00\x00\x00\x88" in retail[0x6f2680:0x6f26e0]
assert b"\x00\x00\x00\x08" in retail[0x6f2300:0x6f2450]
entities=read("nav_entities.cpp")
assert 'DEFINE_KEYFIELD( m_bAffectsFlow, FIELD_BOOLEAN, "affectsFlow" )' in entities
assert 'nav_blockers_can_affect_flow", "1", FCVAR_CHEAT' in entities
for name in ("BlockNav","UnblockNav"):
    f=body(entities,"void CFuncNavBlocker::"+name+"( void )")
    assert f.index("UpdateBlocked();")<f.index("RequestFlowRecompute()")
    assert "wasBlocking != IsBlockingNav( TEAM_ANY ) && m_bAffectsFlow" in f
    assert "nav_blockers_can_affect_flow.GetBool()" in f
f=body(entities,"int CFuncNavBlocker::CalculateBlocked")
assert "bBlocksFlow |= pBlocker->m_bAffectsFlow" in f
assert "return bBlocksFlow ? 2 : ( bBlocked ? 1 : 0 )" in f
area=read("nav_area.cpp")
assert "NAV_MESH_NAV_BLOCKER_AFFECTS_FLOW = 0x08000000" in read("nav.h")
assert "!nav_blockers_can_affect_flow.GetBool() || !( m_attributeFlags & NAV_MESH_NAV_BLOCKER_AFFECTS_FLOW )" in body(area,"bool CNavArea::IsBlocked")
assert "blockKind == 2" in body(area,"void CNavArea::UpdateBlockedFromNavBlockers")
assert "m_attributeFlags |= NAV_MESH_NAV_BLOCKER_AFFECTS_FLOW" in body(area,"void CNavArea::MarkAsBlocked")
assert "m_attributeFlags &= ~NAV_MESH_NAV_BLOCKER_AFFECTS_FLOW" in body(area,"void CNavArea::MarkAsUnblocked")
assert "IsBlocked( TEAM_SURVIVOR, true )" in read("terror/terror_nav_mesh.cpp")
assert "m_bFlowRecomputePending = false;" in body(read("terror/terror_nav_mesh.cpp"),"void TerrorNavMesh::ComputeFlowDistances")
assert "m_bFlowRecomputePending && IsLoaded() && !IsGenerating()" in body(read("terror/terror_nav_mesh.cpp"),"void TerrorNavMesh::Update( void )")
print("PASS source/native contracts")

# Exercise the actual changed method bodies in a small stand-alone fixture.
# Engine geometry and the linked-list container are represented by simple test doubles.
cpp=r"""
#include <assert.h>
#define TERROR 1
enum { MAX_NAV_TEAMS=2, TEAM_ANY=-1, TEAM_SURVIVOR=2 };
constexpr unsigned NAV_MESH_NAV_BLOCKER=0x80000000u;
constexpr unsigned NAV_MESH_NAV_BLOCKER_AFFECTS_FLOW=0x08000000u;
struct Flag { bool value=true; bool GetBool() const {return value;} } nav_blockers_can_affect_flow;
struct TerrorNavArea { enum { NAV_PLAYERCLIP=1 }; };
struct CNavArea {
    unsigned m_attributeFlags=0;
    bool m_isBlocked[2]={};
    bool IsBlocked(int teamID,bool ignoreNavBlockers)const;
};
struct Vector { float x; };
bool IsBoxIntersectingBox(Vector a,Vector b,Vector c,Vector d){return a.x<=d.x && c.x<=b.x;}
struct CFuncNavBlocker;
struct List {
    CFuncNavBlocker *items[2]={};
    int count=0;
    CFuncNavBlocker *operator[](int i){return items[i];}
};
struct CFuncNavBlocker {
    bool m_isBlockingNav[2]={};
    bool m_bAffectsFlow=false;
    Vector m_CachedMins{0},m_CachedMaxs{1};
    static List gm_NavBlockers;
    static int CalculateBlocked(bool*,const Vector&,const Vector&);
};
List CFuncNavBlocker::gm_NavBlockers;
#define FOR_EACH_LL(list,i) for(int i=0;i<list.count;++i)
"""+"int CFuncNavBlocker::CalculateBlocked(bool *pResultByTeam,const Vector &vecMins,const Vector &vecMaxs)"+f+"\n"+"bool CNavArea::IsBlocked(int teamID,bool ignoreNavBlockers)const"+body(area,"bool CNavArea::IsBlocked")+r"""
int main(){
    CFuncNavBlocker ordinary,flow;
    flow.m_bAffectsFlow=true;
    ordinary.m_isBlockingNav[0]=true;
    flow.m_isBlockingNav[1]=true;
    bool teams[2]={true,true};
    auto calc=[&](){return CFuncNavBlocker::CalculateBlocked(teams,{0},{1});};
    assert(calc()==0 && !teams[0] && !teams[1]);
    CFuncNavBlocker::gm_NavBlockers={{&ordinary},1};
    assert(calc()==1 && teams[0] && !teams[1]);
    CFuncNavBlocker::gm_NavBlockers={{&ordinary,&flow},2};
    assert(calc()==2 && teams[0] && teams[1]);
    flow.m_CachedMins={3}; flow.m_CachedMaxs={4};
    assert(calc()==1 && teams[0] && !teams[1]);
    flow.m_CachedMins={0}; flow.m_CachedMaxs={1};
    ordinary.m_isBlockingNav[0]=false;
    assert(calc()==2 && !teams[0] && teams[1]);
    flow.m_isBlockingNav[1]=false;
    assert(calc()==0 && !teams[0] && !teams[1]);
    CNavArea area; area.m_isBlocked[0]=true;
    assert(area.IsBlocked(TEAM_SURVIVOR,true));
    area.m_attributeFlags=NAV_MESH_NAV_BLOCKER;
    assert(area.IsBlocked(TEAM_SURVIVOR,false));
    assert(!area.IsBlocked(TEAM_SURVIVOR,true));
    area.m_attributeFlags|=NAV_MESH_NAV_BLOCKER_AFFECTS_FLOW;
    assert(area.IsBlocked(TEAM_SURVIVOR,true));
    nav_blockers_can_affect_flow.value=false;
    assert(!area.IsBlocked(TEAM_SURVIVOR,true));
    assert(area.IsBlocked(TEAM_SURVIVOR,false));
}
"""
with tempfile.TemporaryDirectory(prefix="nav_blocker_flow_") as directory:
    source=Path(directory)/"test.cpp"; exe=source.with_suffix(".exe")
    source.write_text(cpp,encoding="utf-8")
    subprocess.run(["clang++","-std=c++17",str(source),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print("PASS executable: actual blocker aggregation and IsBlocked predicates")
steam=Path("C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2")
results=[]
for name in ("c5m1_waterfront","c5m2_park","c6m1_riverbank","c6m2_bedlam"):
    maps=list(steam.glob("*/maps/"+name+".bsp"))
    assert maps,name
    p=maps[0]
    with p.open("rb") as f:
        header=f.read(24)
        assert header[:4]==b"VBSP"
        version,off,size,compressed=struct.unpack_from("<4i",header,8)
        f.seek(off); raw=f.read(size)
    if raw.startswith(b"LZMA"):
        import lzma
        n,packed=struct.unpack_from("<II",raw,4)
        prop=raw[12]
        filters=[dict(id=lzma.FILTER_LZMA1,dict_size=struct.unpack_from("<I",raw,13)[0],lc=prop%9,lp=prop//9%5,pb=prop//45)]
        raw=lzma.LZMADecompressor(format=lzma.FORMAT_RAW,filters=filters).decompress(raw[17:17+packed],max_length=n)
    records=[dict(re.findall(rb'"([^"]*)"\s*"([^"]*)"',e)) for e in re.findall(rb'\{([^{}]*)\}',raw)]
    blockers=[e for e in records if e.get(b"classname")==b"func_nav_blocker"]
    enabled=[e.get(b"targetname",b"").decode("latin1") for e in blockers if e.get(b"affectsFlow")==b"1"]
    assert enabled,name
    r=dict(map=name,blockers=len(blockers),affectsFlow=enabled)
    results.append(r); print(json.dumps(r))
print("PASS actual retail BSP entity lumps (4 maps)")
