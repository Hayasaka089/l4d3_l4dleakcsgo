"""Execute production melee geometry with deterministic vector/angle primitives.

Retail evidence: Win32 server.dll SHA-256 6c543884961f87b8a86cebfc980eabc8501b63387397f1ee583d9e32cecc9950.
103e9f90/103e9fe0: yaw/pitch; 103ebe90: four normalized inter-frame samples;
103eb3b0: projected range and 4/16-unit trace hull; 103d43a0: raw seconds.
This is a geometry fixture, not an engine collision or gameplay test.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
src = (ROOT / "game/shared/terror/terror_melee_weapon.cpp").read_text("utf-8")
info = (ROOT / "game/shared/terror/melee_weapon_info.h").read_text("utf-8")
parser = (ROOT / "game/shared/terror/melee_weapon_info.cpp").read_text("utf-8")


def block(source, anchor):
    start = source.index(anchor)
    end = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


enum = block(info, "enum MeleeSwingDirection_t") + ";"
methods = [
    "float CTerrorMeleeWeapon::GetSwingYawForDirection(",
    "float CTerrorMeleeWeapon::GetSwingPitchForDirection(",
    "Vector CTerrorMeleeWeapon::GetSwingDirectionAtProgress(",
    "static float TerrorMeleeHullExtent(",
    "static Vector TerrorMeleeSampleDirection(",
    "static float TerrorMeleeTraceDistance(",
]
cpp = r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
struct Vector {
    float x=0,y=0,z=0;
    Vector operator+(Vector b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vector operator-(Vector b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vector operator*(float s) const { return {x*s,y*s,z*s}; }
};
struct QAngle { float x,y,z; };
float DotProduct(Vector a,Vector b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
float VectorNormalize(Vector &v) {
    float n=sqrtf(DotProduct(v,v)); if(n) v=v*(1/n); return n;
}
float clamp(float f,float a,float b) { return f<a?a:(f>b?b:f); }
float Lerp(float f,float a,float b) { return a+(b-a)*f; }
void AngleVectors(QAngle a,Vector *v) {
    const float rad=3.14159265358979323846f/180;
    const float p=a.x*rad,y=a.y*rad;
    *v={cosf(p)*cosf(y),cosf(p)*sinf(y),-sinf(p)};
}
''' + enum + r'''
struct CTerrorMeleeWeapon {
    float GetSwingYawForDirection(MeleeSwingDirection_t);
    float GetSwingPitchForDirection(MeleeSwingDirection_t);
    Vector GetSwingDirectionAtProgress(const QAngle&,MeleeSwingDirection_t,MeleeSwingDirection_t,float);
};
''' + "\n".join(block(src, name) for name in methods) + r'''
void near(float actual,float expected) { assert(fabsf(actual-expected)<0.0001f); }
int main() {
    CTerrorMeleeWeapon w;
    const float yaw[]={0,0,-45,45,-45,-45,45,45};
    const float pitch[]={-45,45,0,0,-45,45,45,-45};
    for(int i=0;i<8;++i) {
        auto d=static_cast<MeleeSwingDirection_t>(i);
        near(w.GetSwingYawForDirection(d),yaw[i]);
        near(w.GetSwingPitchForDirection(d),pitch[i]);
        Vector actual=w.GetSwingDirectionAtProgress({0,0,0},d,d,0.5f);
        Vector expected;
        AngleVectors({pitch[i],yaw[i],0},&expected);
        near(actual.x,expected.x); near(actual.y,expected.y); near(actual.z,expected.z);
        assert(actual.x>0);
        for(int j=0;j<8;++j) {
            auto end=static_cast<MeleeSwingDirection_t>(j);
            near(TerrorMeleeHullExtent(d,end),i>=2&&i<=3&&j>=2&&j<=3?4:16);
        }
    }
    const Vector a=w.GetSwingDirectionAtProgress({0,0,0},MELEE_DIR_NE,MELEE_DIR_SW,0);
    const Vector b=w.GetSwingDirectionAtProgress({0,0,0},MELEE_DIR_NE,MELEE_DIR_SW,1);
    assert(a.z>0&&a.y<0&&b.z<0&&b.y>0);
    const Vector center=w.GetSwingDirectionAtProgress({0,0,0},MELEE_DIR_NE,MELEE_DIR_SW,0.5f);
    near(center.x,1); near(center.y,0); near(center.z,0);
    near(TerrorMeleeTraceDistance({1,0,0},a,70),35);
    near(TerrorMeleeTraceDistance({1,0,0},center,70),70);
    Vector previous=a;
    for(int i=0;i<4;++i) {
        Vector sample=TerrorMeleeSampleDirection(a,b,i);
        near(DotProduct(sample,sample),1);
        assert(sample.x>0);
        assert(sample.z<=previous.z+0.0001f);
        if(i==0) near(DotProduct(sample,a),1);
        if(i==3) near(DotProduct(sample,b),1);
        previous=sample;
    }
    const Vector rotated=w.GetSwingDirectionAtProgress({10,90,0},MELEE_DIR_N,MELEE_DIR_S,0.5f);
    near(rotated.x,0); assert(rotated.y>0.98f&&rotated.z<0);
    puts("PASS: eight native directions, diagonal pitch/yaw, projected range, 64 hull pairs, four unit samples");
}
'''
start = block(src, "void CTerrorMeleeWeapon::StartMeleeSwing(")
swing = block(src, "void CTerrorMeleeWeapon::DoMeleeSwing(")
assert "m_flSwingStartTime + flStartTime" in start
assert "m_flSwingStartTime + flEndTime" in start
assert "m_vecPreviousSwingDirection.Init()" in start
assert "i < 4" in swing and "TerrorMeleeSampleDirection( previousDirection, currentDirection, i )" in swing
assert "MASK_SHOT | CONTENTS_GRATE" in swing
assert "m_vecPreviousSwingDirection = currentDirection" in swing
assert "pAnim->duration = 1.0f" in parser
assert "DEFINE_PRED_FIELD( m_vecPreviousSwingDirection, FIELD_VECTOR, 0 )" in src
with tempfile.TemporaryDirectory(prefix="terror_melee_arc_") as directory:
    path = Path(directory) / "test.cpp"
    exe = path.with_suffix(".exe")
    path.write_text(cpp, encoding="utf-8")
    subprocess.run(["clang++", "-std=c++17", str(path), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
