"""Exercise production filter selection and the analytic HLSL color functions."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
filters = (ROOT / 'game/client/terror/TerrorVisualFilters.cpp').read_text(encoding='utf-8')
character = (ROOT / 'materialsystem/stdshaders/character_ps20b.fxc').read_text(encoding='utf-8')
scene = (ROOT / 'materialsystem/stdshaders/terror_visual_filter_ps30.fxc').read_text(encoding='utf-8')


def function(text, signature):
    start = text.index(signature)
    opening = text.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


production = '\n'.join([
    function(filters, 'int PreviewLayerForFilter('),
    function(filters, 'float TerrorVisualFilters::GetCharacterStrength('),
    function(filters, 'float TerrorVisualFilters::GetTF2Strength('),
    function(character, 'float3 CharacterTF2Warp('),
    function(scene, 'float Luma('),
    function(scene, 'float3 TF2Palette('),
])

# Only engine/HLSL scalar/vector primitives are substituted. Selection, warp and
# palette bodies above come directly from the production C++/HLSL sources.
fixture = r'''
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "TerrorVisualFilters.h"
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::exit(1); } } while (0)
int activeSlot = 0, selection[2] = {0,0};
float strength[2] = {1,1};
int GET_ACTIVE_SPLITSCREEN_SLOT() { return activeSlot; }
template<class T> T clamp(T x,T lo,T hi) { return std::clamp(x,lo,hi); }
struct SplitScreenConVarRef {
    const char *name;
    explicit SplitScreenConVarRef(const char *n): name(n) {}
    int GetInt(int slot) const { CHECK(!std::strcmp(name,"cl_visual_filter")); return selection[slot]; }
    float GetFloat(int slot) const { CHECK(!std::strcmp(name,"cl_visual_filter_strength")); return strength[slot]; }
};
struct float3 {
    float x,y,z;
    float3(float a,float b,float c):x(a),y(b),z(c) {}
};
float3 operator+(float3 a,float3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
float3 operator*(float3 a,float3 b) { return {a.x*b.x,a.y*b.y,a.z*b.z}; }
float3 operator*(float3 a,float b) { return {a.x*b,a.y*b,a.z*b}; }
float3 operator*(float a,float3 b) { return b*a; }
float dot(float3 a,float3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
float saturate(float a) { return std::clamp(a,0.0f,1.0f); }
float smoothstep(float a,float b,float v) { float t=saturate((v-a)/(b-a)); return t*t*(3-2*t); }
float3 lerp(float3 a,float3 b,float t) { return a*(1-t)+b*t; }
''' + production + r'''
int main() {
    CHECK(TerrorVisualFilters::WalkingDead==35 && TerrorVisualFilters::TF2==36 && TerrorVisualFilters::Count==37);
    for (int id=0;id<TerrorVisualFilters::Count;++id) {
        const int expected=id==35?1:id==36?2:0;
        CHECK(PreviewLayerForFilter(id)==expected);
        // A material frame is used only for its own card, otherwise neutral.
        for (int valid=0;valid<8;++valid) {
            const int layer=(valid&(1<<expected))?PreviewLayerForFilter(id):0;
            CHECK(layer==0 || (layer==1 && id==35) || (layer==2 && id==36));
        }
        for (int slot=0;slot<2;++slot) {
            activeSlot=slot; selection[slot]=id; selection[1-slot]=36-id;
            for (float value : {-1.0f,0.0f,0.35f,1.0f,2.0f}) {
                strength[slot]=value; strength[1-slot]=1;
                const float amount=std::clamp(value,0.0f,1.0f);
                CHECK(TerrorVisualFilters::GetCharacterStrength()==(id==35?amount:0));
                CHECK(TerrorVisualFilters::GetTF2Strength()==(id==36?amount:0));
            }
        }
    }
    float previous=-1;
    for (int i=0;i<=4096;++i) {
        const float h=float(i)/4096;
        const float3 color=CharacterTF2Warp(h);
        const float luminance=Luma(color);
        CHECK(std::isfinite(luminance) && luminance+0.00001f>=previous);
        CHECK(color.x>=0 && color.y>=0 && color.z>=0);
        CHECK(color.x<1.12f && color.y<1.12f && color.z<1.12f);
        previous=luminance;
        const float3 paint=TF2Palette(float3(h,h,h));
        CHECK(std::isfinite(Luma(paint)) && paint.x<=1.07f && paint.z<=1.07f);
    }
    const float3 shadow=CharacterTF2Warp(0), light=CharacterTF2Warp(1), black=TF2Palette(float3(0,0,0));
    CHECK(shadow.z>shadow.x && light.x>light.z);
    CHECK(black.x==0 && black.y==0 && black.z==0);
    std::puts("PASS: production TF2/comic selection per split-screen slot, independent preview layers, continuous bounded light ramp, cool shadows/warm highlights, black preservation.");
}
'''
setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
with tempfile.TemporaryDirectory(prefix='tf2_filter_', dir=ROOT/'porting/tests') as folder:
    work = Path(folder)
    (work/'tf2.cpp').write_text(fixture, encoding='utf-8')
    (work/'TerrorVisualFilters.h').write_bytes((ROOT/'game/client/terror/TerrorVisualFilters.h').read_bytes())
    command = work/'check.cmd'
    command.write_text(
        f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\n'
        'cl /nologo /EHsc /std:c++17 tf2.cpp /Fe:tf2.exe\n'
        'if errorlevel 1 exit /b 1\ntf2.exe\n', encoding='ascii')
    result = subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=work,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    print(result.stdout, flush=True)
    assert result.returncode == 0, result.stdout
