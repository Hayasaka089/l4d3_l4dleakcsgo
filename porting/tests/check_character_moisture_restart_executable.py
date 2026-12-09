"""Execute the real wetness cache reset/lookup and live band sampling blocks."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'game/client/entityoriginmaterialproxy.cpp').read_bytes().decode('latin1')
mode = (ROOT / 'game/client/terror/TerrorClientMode.cpp').read_text(encoding='utf-8')
assert 'ListenForGameEvent( "round_start" )' in mode
round_start = mode.index('FStrEq( pszName, "round_start" )')
assert 'ResetTerrorCharacterMoistureHistory();' in mode[round_start:round_start+2000]
epoch = source[source.index('static unsigned int s_nCharacterMoistureEpoch'):source.index('#endif', source.index('static unsigned int s_nCharacterMoistureEpoch'))]
reset = source[source.index('if ( m_nMoistureEpoch !='):source.index('#endif', source.index('if ( m_nMoistureEpoch !='))]
lookup = source[source.index('int index = -1;', source.index('virtual void OnBind( C_BaseEntity *entity )', source.index('class CCharacterWetnessProxy'))):source.index('Vector mins, maxs;', source.index('int index = -1;', source.index('class CCharacterWetnessProxy')))]
sample_begin = source.index('for ( int band = 0; band < 8; ++band )', source.index('state.nextRainSample = gpGlobals->curtime + 0.2f;'))
sample_end = source.index('state.time = gpGlobals->curtime;', sample_begin)
sample = source[sample_begin:sample_end]
cpp = r'''
#include <assert.h>
#include <stdio.h>
#include <math.h>
struct Globals { float curtime=100; } globals,*gpGlobals=&globals;
struct Entity {} actor;
struct EHANDLE { Entity* p=nullptr; Entity* Get(){return p;} void operator=(Entity* e){p=e;} };
struct Moisture { EHANDLE entity; float bands[8],time,waterZ,rain,scorch; bool contact; int frame,segmentCount; };
struct States { Moisture data[4]{};int size=0;void RemoveAll(){size=0;}int Count(){return size;}void Remove(int i){data[i]=data[--size];}int AddToTail(Moisture m){data[size]=m;return size++;}Moisture& operator[](int i){return data[i];} };
struct Vector { float x,y,z; Vector(float a,float b,float c):x(a),y(b),z(c){} };
enum { CONTENTS_WATER=32 };
struct Trace { bool water=false;int GetPointContents(Vector p,int){return water && p.z<4?CONTENTS_WATER:0;} } trace,*enginetrace=&trace;
float MAX(float a,float b){return a>b?a:b;}float clamp(float x,float a,float b){return x<a?a:x>b?b:x;}
''' + epoch + r'''
struct Proxy { unsigned int m_nMoistureEpoch=0; States m_States;
 Moisture& Bind(Entity* entity){
''' + reset + lookup + r'''
 return state;
 }
 void Sample(Moisture& state,float elapsed){float dryTime=10,height=8;Vector origin(0,0,0);
''' + sample + r'''
 }
};
int main(){
 Proxy a,b; Moisture& before=a.Bind(&actor);before.bands[0]=1;before.segmentCount=5;before.scorch=.6f;
 b.Bind(&actor).bands[7]=1;
 globals.curtime=110;
 assert(a.Bind(&actor).bands[0]==1&&b.Bind(&actor).bands[7]==1);
 ResetTerrorCharacterMoistureHistory();
 Moisture& fresh=a.Bind(&actor);
 assert(fresh.entity.Get()==&actor&&fresh.time==110&&fresh.frame==-1);
 assert(fresh.segmentCount==0&&fresh.bands[0]==0&&fresh.scorch==0);
 assert(b.Bind(&actor).bands[7]==0);
 for(float wet:fresh.bands)assert(wet==0);
 trace.water=true; a.Sample(fresh,0);assert(fresh.bands[0]==1&&fresh.bands[7]==0);
 trace.water=false;fresh.rain=.25f;a.Sample(fresh,2);assert(fabsf(fresh.bands[7]-.5f)<.001f);
 assert(a.Bind(&actor).bands[7]==fresh.bands[7]);
 puts("PASS: same entity and monotonic time reset all material caches, new water and rain still accumulate");
}
'''
with tempfile.TemporaryDirectory(prefix='moisture_restart_') as directory:
    path = Path(directory) / 'test.cpp'
    exe = path.with_suffix('.exe')
    path.write_text(cpp, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
