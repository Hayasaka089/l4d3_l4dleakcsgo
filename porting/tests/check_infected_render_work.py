"""Check real lookup helpers and old/new interior-grid output without running a game."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[2]
client = (root/'game/client/terror/c_infected.cpp').read_text(encoding='cp1252')
interior = (root/'game/client/terror/infected_wound_interior.h').read_text()
old = subprocess.check_output(
    ['git', 'show', 'HEAD:l4d3-csgobranch/game/client/terror/c_infected.cpp'], cwd=root
).decode('cp1252').replace('\r\n', '\n')

def function(text, name):
    start = text.index(name)
    opening = text.index('{', start)
    end, depth = opening + 1, 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]

point = function(interior, 'static Vector TerrorInteriorPoint(')
point = point.replace('{', '{\n ++evaluations;', 1)

def grid_loop(text, optimized):
    start = text.index('// A closed, corrugated core')
    if optimized:
        start = text.index('TerrorInteriorVertex grid[', start)
    else:
        start = text.index('for ( int ring = 0;', start)
    end = text.index('TerrorInteriorVertex clipped[4];', start)
    return text[start:end] + '\n for(int k=0;k<3;++k) output.push_back(vertices[k]);\n }\n'

fixture = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <thread>
#include <vector>
#define TERROR_MAX_WOUNDS 8
#define TERROR_MAX_BULLET_WOUNDS 32
#define Q_snprintf snprintf
void Q_strncpy(char *out,const char *in,int size) { snprintf(out,size,"%s",in); }
#include "terror/infected_material_vars.h"
struct FakeMaterial {
 std::vector<std::string> names;
 unsigned scans=0;
 std::string *FindVarFast(const char *name,unsigned *token) {
  if(*token && *token<=names.size() && names[*token-1]==name) return &names[*token-1];
  ++scans;
  for(unsigned i=0;i<names.size();++i) if(names[i]==name) { *token=i+1;return &names[i]; }
  return nullptr;
 }
};
struct Vector {
 float x,y,z;
 Vector(float a=0,float b=0,float c=0):x(a),y(b),z(c){}
 Vector operator+(Vector b)const { return {x+b.x,y+b.y,z+b.z}; }
};
struct matrix3x4_t {float m[3][4];};
void VectorTransform(Vector p,const matrix3x4_t &m,Vector &o) {
 o={m.m[0][0]*p.x+m.m[0][1]*p.y+m.m[0][2]*p.z+m.m[0][3],
    m.m[1][0]*p.x+m.m[1][1]*p.y+m.m[1][2]*p.z+m.m[1][3],
    m.m[2][0]*p.x+m.m[2][1]*p.y+m.m[2][2]*p.z+m.m[2][3]};
}
struct TerrorInteriorVertex {Vector position;float u,v;};
static int evaluations;
''' + point
for name, text, optimized in [('Baseline', old, False), ('Optimized', client, True)]:
    fixture += f'''
void {name}(Vector center,Vector radius,const matrix3x4_t &headToPose,
            std::vector<TerrorInteriorVertex> &output) {{
 const int slices=20,rings=10;
''' + grid_loop(text, optimized) + '\n}\n'

fixture += r'''
int main() {
 auto &cache=TerrorInfectedVars();
 std::set<std::string> names;
 for(auto &name:cache.names) { assert(name[0]=='$');assert(strlen(name)<48);names.insert(name); }
 assert(names.size()==TERROR_VAR_COUNT);
 assert(!strcmp(cache.names[TERROR_VAR_WOUND_FIRST],"$ellipsoidcenter"));
 assert(!strcmp(cache.names[TERROR_VAR_WOUND_FIRST+7*4+3],"$ellipsoid8culltype"));
 assert(!strcmp(cache.names[TERROR_VAR_UP_FIRST+7],"$ellipsoidup8"));
 assert(!strcmp(cache.names[TERROR_VAR_BULLET_FIRST+31],"$bulletwound31"));
 FakeMaterial a;
 for(auto &name:cache.names) a.names.emplace_back(name);
 for(int pass=0;pass<100;++pass) for(int slot=0;slot<TERROR_VAR_COUNT;++slot) {
  bool found=false;auto *value=TerrorFindInfectedVar(&a,slot,&found);
  assert(found && value && *value==cache.names[slot]);
 }
 assert(a.scans==TERROR_VAR_COUNT);
 std::reverse(a.names.begin(),a.names.end()); // material replacement/reordering
 for(int slot=0;slot<TERROR_VAR_COUNT;++slot) {
  bool found=false;auto *value=TerrorFindInfectedVar(&a,slot,&found);
  assert(found && value && *value==cache.names[slot]);
 }
 a.names.clear(); bool found=true;
 assert(!TerrorFindInfectedVar(&a,TERROR_VAR_WOUNDED,&found) && !found);
 cache.tokens[0]=0x1234;
 std::thread worker([]{ auto &local=TerrorInfectedVars();assert(local.tokens[0]==0);local.tokens[0]=0xabcd; });
 worker.join();assert(cache.tokens[0]==0x1234);
 puts("PASS: unique field names, fast lookup reuse, material reordering/missing values, thread isolation");
 for(int sample=0;sample<25;++sample) {
  matrix3x4_t pose;
  for(int i=0;i<3;++i)for(int j=0;j<4;++j)pose.m[i][j]=(sample+i*4+j)*.07f;
  Vector center(sample*.5f,-sample*.8f,3),radius(2+sample*.1f,3,4);
  std::vector<TerrorInteriorVertex> before,after;
  evaluations=0;Baseline(center,radius,pose,before);assert(evaluations==1200);
  evaluations=0;Optimized(center,radius,pose,after);assert(evaluations==231);
  assert(before.size()==after.size());
  assert(!memcmp(before.data(),after.data(),before.size()*sizeof(TerrorInteriorVertex)));
 }
 puts("PASS: 25 poses, bit-identical interior position/UV/triangle order; evaluations 1200 -> 231 per draw");
}
'''
out = root/'porting/build_validation/stutter2_probe'
out.mkdir(parents=True, exist_ok=True)
(out/'probe.cpp').write_text(fixture)
setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
command = out/'check.cmd'
command.write_text(f'''@echo off
call "{setup}" >nul
cl /nologo /std:c++17 /EHsc /O2 /MD /I"{root / 'game/client'}" probe.cpp /Fe:probe.exe
if errorlevel 1 exit /b 1
probe.exe
''')
result = subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=out, capture_output=True, text=True)
(out/'result.txt').write_text(result.stdout + result.stderr)
print(result.stdout + result.stderr)
raise SystemExit(result.returncode)
