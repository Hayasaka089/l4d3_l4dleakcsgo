"""Compile production shoulder smoothing and exercise frame rates and angle seams."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT/'game/client/terror/TerrorClientMode.cpp').read_text(encoding='utf-8')


def function(signature, text=source):
    start = text.index(signature)
    opening = text.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


production = '\n'.join([
    function('static float TerrorShoulderCollisionFraction('),
    function('static QAngle TerrorShoulderAimCorrection('),
    function('static void TerrorIncapacitatedShoulderOffset('),
])
fixture = r'''
#include <algorithm>
#include <cmath>
#include <cstdio>
using std::clamp;
#define MAX(a,b) (((a)>(b))?(a):(b))
#define CHECK(c) do{if(!(c)){std::printf("FAIL line %d: %s\n",__LINE__,#c);return 1;}}while(0)
struct QAngle {float x,y,z;QAngle(float a=0,float b=0,float c=0):x(a),y(b),z(c){}};
using Vector=QAngle;
float Lerp(float t,float a,float b){return a+t*(b-a);}
float SimpleSpline(float t){return t*t*(3.0f-2.0f*t);}
float AngleNormalize(float a){a=std::remainder(a,360.0f);return a;}
float AngleDiff(float a,float b){return AngleNormalize(a-b);}
''' + production + r'''
int main(){
    // A wall must retract immediately; moving away recovers without a pop.
    CHECK(TerrorShoulderCollisionFraction(1.0f,0.2f,1.0f/60)==0.2f);
    const float recovery=TerrorShoulderCollisionFraction(0.2f,1.0f,1.0f/60);
    CHECK(recovery>0.2f && recovery<0.4f);
    CHECK(TerrorShoulderCollisionFraction(recovery,0.1f,1.0f/60)==0.1f);
    CHECK(TerrorShoulderCollisionFraction(0.2f,1.0f,0)==0.2f);
    float collisionResults[3],aimResults[3];int n=0;
    for(int fps:{30,60,144}){
        float fraction=0.2f;QAngle correction;
        for(int frame=0;frame<fps;++frame){
            fraction=TerrorShoulderCollisionFraction(fraction,1.0f,1.0f/fps);
            correction=TerrorShoulderAimCorrection(correction,QAngle(0,15,0),1.0f/fps);
        }
        collisionResults[n]=fraction;aimResults[n++]=correction.y;
        CHECK(std::fabs(fraction-1)<0.0001f && std::fabs(correction.y-15)<0.0001f);
    }
    CHECK(std::fabs(collisionResults[0]-collisionResults[2])<0.00001f);
    CHECK(std::fabs(aimResults[0]-aimResults[2])<0.0001f);
    const QAngle closeToFar=TerrorShoulderAimCorrection(QAngle(0,15,0),QAngle(),1.0f/60);
    CHECK(closeToFar.y>10 && closeToFar.y<15); // No 15-degree one-frame jump.
    const QAngle seam=TerrorShoulderAimCorrection(QAngle(179,179,0),QAngle(-179,-179,0),1.0f/60);
    CHECK(std::fabs(AngleDiff(seam.y,179))<1); // Take the short arc at +/-180.
    const QAngle paused=TerrorShoulderAimCorrection(QAngle(3,5,0),QAngle(),0);
    CHECK(paused.x==3 && paused.y==5);
    // Only the correction is filtered: the same offset preserves an immediate
    // 20-degree command turn, including across the -180/180 representation seam.
    CHECK(std::fabs(AngleDiff(AngleNormalize(-171+5),AngleNormalize(169+5))-20)<0.001f);
    // Native incap roll/dizzy behavior has a separate read-only binary audit.
    Vector downedOffset(85,24,8);QAngle requestedAim(-89,70,0),positionAim=requestedAim;
    TerrorIncapacitatedShoulderOffset(downedOffset,positionAim,0);
    CHECK(requestedAim.x==-89 && positionAim.x==-10); // Only camera placement is limited.
    CHECK(std::fabs(downedOffset.x-63.75f)<0.001f && std::fabs(downedOffset.y-15.6f)<0.001f);
    const float radians=positionAim.x*3.14159265f/180;
    const float cameraHeight=16+downedOffset.x*std::sin(radians)+downedOffset.z*std::cos(radians);
    CHECK(cameraHeight>24); // Looking straight up no longer forces the boom into the floor.
    Vector revivedOffset(85,24,8);QAngle revivedPosition(-80,70,0);
    TerrorIncapacitatedShoulderOffset(revivedOffset,revivedPosition,1);
    CHECK(revivedOffset.x==85 && revivedOffset.y==24 && revivedOffset.z==8 && revivedPosition.x==-80);
    std::puts("production shoulder/downed camera passed: 30/60/144 FPS, walls, near/far targets, angle seams, pause and revival");
}
'''
setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
with tempfile.TemporaryDirectory(prefix='shoulder_motion_', dir=ROOT/'porting/tests') as folder:
    work = Path(folder)
    (work/'camera.cpp').write_text(fixture, encoding='utf-8')
    command = work/'check.cmd'
    command.write_text(
        f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\n'
        'cl /nologo /EHsc /std:c++17 camera.cpp /Fe:camera.exe\n'
        'if errorlevel 1 exit /b 1\ncamera.exe\n', encoding='ascii')
    result = subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=work,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    print(result.stdout, flush=True)
    assert result.returncode == 0, result.stdout
