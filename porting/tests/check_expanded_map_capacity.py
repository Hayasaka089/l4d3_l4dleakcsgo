"""Execute production leaf interning and collision layout at BSP boundaries."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'utils/vbsp/staticprop.cpp').read_text(encoding='latin1')
start = source.index('static std::map< std::vector<unsigned short>, int >')
end = source.index('\n#endif', start)
interning = source[start:end]
collision = (ROOT / 'engine/cmodel_private.h').read_text(encoding='latin1')
start = collision.index('struct cbrush_t\n{')
brush = collision[start:collision.index('\n};', start) + 3]
lighting = (ROOT / 'engine/lightcache.cpp').read_text(encoding='latin1')
start = lighting.index('\t#ifdef TERROR\n\t// The final increment must represent 32768;')
loop = lighting[start:lighting.index('\n\t{', start)]
bsp = (ROOT / 'public/bspfile.h').read_text(encoding='latin1')
start = bsp.index('#if !defined( BSP_USE_LESS_MEMORY )')
limits = bsp[start:bsp.index('#endif // BSP_USE_LESS_MEMORY', start)] + '\n#endif\n'
prefix = r'''
#include <map>
#include <vector>
#include <cassert>
#include <stdexcept>
#include <cstdio>
#define NUMSIDES_BOXBRUSH 0xFFFF
template<class T> struct CUtlVector {
 std::vector<T> data;
 int Count() const { return static_cast<int>(data.size()); }
 const T& operator[](int i) const { return data[i]; }
 void AddToTail(const T& v) { data.push_back(v); }
};
struct StaticPropLeafLump_t { unsigned short m_Leaf; };
static CUtlVector<StaticPropLeafLump_t> s_StaticPropLeafLump;
[[noreturn]] void Error(const char*) { throw std::runtime_error("BSP capacity"); }
'''
light_loop_test = ('struct World { int numworldlights; };\n'
                   'struct { World* worldbrush; } host_state;\n'
                   'void CheckLightLoop() {\n'
                   'World world{MAX_MAP_WORLDLIGHTS}; host_state.worldbrush=&world;\n'
                   'int visits=0, last=-1;\n' + loop +
                   '\n { ++visits; last=i; assert(i>=0); }\n'
                   'assert(visits==MAX_MAP_WORLDLIGHTS && last==MAX_MAP_WORLDLIGHTS-1);\n}\n')
checks = r'''
int main() {
 CheckLightLoop();
 cbrush_t brush{};
#ifdef TERROR
 static_assert(MAX_MAP_BRUSHSIDES == 262144, "expanded brush sides");
 static_assert(MAX_MAP_WORLDLIGHTS == 32768, "expanded lights");
 static_assert(MAX_MAP_LIGHTING == 0x4000000, "existing lightmap declaration");
 for (unsigned int offset : {65535u,65536u,196608u,262143u}) {
   brush.firstbrushside=offset; assert(brush.firstbrushside==offset);
 }
 brush.SetBox(32767); assert(brush.IsBox() && brush.GetBox()==32767);
 CUtlVector<unsigned short> leaves;
 leaves.data={1,2,3};
 assert(InternStaticPropLeaves(leaves)==0);
 for(int i=0;i<100000;++i) assert(InternStaticPropLeaves(leaves)==0);
 assert(s_StaticPropLeafLump.Count()==3);
 leaves.data={3,2,1};
 assert(InternStaticPropLeaves(leaves)==3); // exact order retained
 s_StaticPropLeafRanges.clear(); s_StaticPropLeafLump.data.clear();
 // Fill every representable entry, including the very last one.
 for(int i=0;i<65536;++i) {
   leaves.data={static_cast<unsigned short>(i)};
   assert(InternStaticPropLeaves(leaves)==i);
 }
 leaves.data={65535}; assert(InternStaticPropLeaves(leaves)==65535);
 leaves.data={0,1};
 bool rejected=false;
 try { InternStaticPropLeaves(leaves); } catch(const std::runtime_error&) { rejected=true; }
 assert(rejected && s_StaticPropLeafLump.Count()==65536);
 s_StaticPropLeafRanges.clear(); s_StaticPropLeafLump.data.clear();
 leaves.data.resize(65536);
 rejected=false;
 try { InternStaticPropLeaves(leaves); } catch(const std::runtime_error&) { rejected=true; }
 assert(rejected && s_StaticPropLeafLump.Count()==0);
 leaves.data={8,9}; assert(InternStaticPropLeaves(leaves)==0);
 puts("TERROR: collision offsets, 100000 shared props, ordered leaf ranges, exact capacity, overflow rejection and reset PASS");
#else
 static_assert(MAX_MAP_BRUSHSIDES == 65536, "original brush sides");
 static_assert(MAX_MAP_WORLDLIGHTS == 8192, "original lights");
 static_assert(MAX_MAP_LIGHTING == 0x1000000, "original lightmaps");
 static_assert(sizeof(brush.firstbrushside)==2, "original collision layout");
 puts("Original CSGO capacities and collision layout PASS");
#endif
}
'''
with tempfile.TemporaryDirectory(prefix='expanded_maps_', dir=ROOT / 'porting/build_validation', ignore_cleanup_errors=True) as folder:
    work = Path(folder)
    (work / 'test.cpp').write_text(prefix + limits + brush + '\n#ifdef TERROR\n' + interning + '\n#endif\n' + light_loop_test + checks)
    setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
    command = work / 'check.cmd'
    command.write_text(f'@echo off\ncall "{setup}" >nul\n'
                       'cl /nologo /EHsc /std:c++17 /DTERROR test.cpp /Fe:terror.exe\n'
                       'if errorlevel 1 exit /b 1\nterror.exe\nif errorlevel 1 exit /b 1\n'
                       'cl /nologo /EHsc /std:c++17 test.cpp /Fe:original.exe\n'
                       'if errorlevel 1 exit /b 1\noriginal.exe\n')
    subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=work, check=True)
