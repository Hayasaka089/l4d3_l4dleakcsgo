"""Native sustain-entry population clear, with actual production NAV method."""
from pathlib import Path
import mmap
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT/"game/server/terror/terror_nav_mesh.cpp").read_text(encoding="latin1")
start = source.index("void TerrorNavMesh::RemoveWanderersInActiveAreaSet(")
end = source.index("{", start)+1
depth = 1
while depth:
    depth += (source[end]=="{") - (source[end]=="}")
    end += 1

with open("C:/ReverseEngineering/L4D2/Server/Binary/server.so","rb") as f, mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as d:
    ph=struct.unpack_from("<I",d,28)[0]
    stride,count=struct.unpack_from("<HH",d,42)
    seg=[struct.unpack_from("<8I",d,ph+i*stride) for i in range(count)]
    def off(a):
        return next(o+a-v for t,o,v,p,s,m,g,l in seg if t==1 and v<=a<v+s)
    for a,b in ((0x869d35,0x968350),(0x96835c,0x978960)):
        assert d[off(a)]==0xe8 and a+5+struct.unpack_from("<i",d,off(a)+1)[0]==b
    assert d[off(0x978bdc):off(0x978bdc)+10]==bytes.fromhex("c7822801000000000000")
    assert d[off(0xc12be8):off(0xc12be8)+15]==b"ForEachSurvivor"

fixture = r'''
#include <cassert>
#include <vector>
#define FOR_EACH_VEC(v,i) for(int i=0;i<(int)(v).size();++i)
struct CNavArea {virtual ~CNavArea(){}};
struct TerrorNavArea:CNavArea {
 int latent=9,live=4;float density=2;
 void SetWanderingPopulation(int n){latent=n;}
};
struct CTerrorPlayer {
 bool survivor=true,alive=true;
 bool IsSurvivor()const{return survivor;}bool IsAlive()const{return alive;}
 std::vector<CNavArea*> m_activeSet;
};
std::vector<CTerrorPlayer*> players;
struct Globals {int maxClients=0;} globals,*gpGlobals=&globals;
CTerrorPlayer* UTIL_PlayerByIndex(int i){return players.at(i-1);}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer*p){return p;}
struct TerrorNavMesh{void RemoveWanderersInActiveAreaSet();};
''' + source[start:end] + r'''
int main(){
 TerrorNavArea a,b,c,d,e;CNavArea foreign;
 CTerrorPlayer s1,s2,dead,infected;
 dead.alive=false;infected.survivor=false;
 s1.m_activeSet={&a,&b,nullptr,&foreign};s2.m_activeSet={&b,&c};
 dead.m_activeSet={&d};infected.m_activeSet={&e};
 players={nullptr,&s1,&s2,&dead,&infected};globals.maxClients=5;
 TerrorNavMesh mesh;mesh.RemoveWanderersInActiveAreaSet();
 assert(a.latent==0&&b.latent==0&&c.latent==0&&d.latent==9&&e.latent==9);
 assert(a.live==4&&a.density==2&&s1.m_activeSet.size()==4);
 mesh.RemoveWanderersInActiveAreaSet();assert(a.latent==0&&d.latent==9);
}
'''
with tempfile.TemporaryDirectory(prefix="peak_active_population_") as tmp:
    p=Path(tmp)
    (p/"test.cpp").write_text(fixture)
    (p/"test.cmd").write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    subprocess.run(["cmd","/d","/c","test.cmd"],cwd=p,check=True)
print("PASS: native sustain-entry active population clear (production NAV method)")
