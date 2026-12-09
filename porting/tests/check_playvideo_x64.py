"""Regression checks for actual playvideo provider selection and filename composition."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
src = (root / 'game/client/vgui_video.cpp').read_text(encoding='utf-8-sig')

def function(name):
    start = src.index(name)
    brace = src.index('{', start)
    depth = 1
    for i in range(brace + 1, len(src)):
        depth += (src[i] == '{') - (src[i] == '}')
        if depth == 0:
            return src[start:i+1]
    raise AssertionError(name)

begin = function('bool VideoPanel::BeginPlayback(')
draw = function('float VideoPanel::DrawMovieFrame(')
destroy = function('VideoPanel::~VideoPanel(')
stop = function('void VideoPanel::StopPlayback(')
close = function('void VideoPanel::OnClose(')
create = function('bool VideoPanel_Create(')
compose = function('void ComposeBinkFilename(')
assert 'g_pBIK->' not in re.sub(r'//[^\n]*', '', begin + draw + stop + destroy)
assert re.search(r'if\s*\(\s*!bik\s*&&\s*!g_pBIK\s*\)', begin)
assert begin.index('FFmpegVideoServices_Init()') < begin.index('CreateVideoMaterial(')
assert re.search(r'if\s*\(\s*!m_pFFmpegMaterial\s*\)\s*return false;', begin)
assert 'StartVideo()' in begin and 'GetVideoImageSize(' in begin
assert re.search(r'if\s*\(\s*!pBik\s*\)\s*return false;', begin)
assert 'pBik->CreateMaterial(' in begin
assert re.search(r'BeginPlayback\([^)]*\)\s*==\s*false\s*\)\s*\{\s*delete pVideoPanel;\s*return false;', create)
for body in (destroy, stop):
    assert 'DestroyVideoMaterial( m_pFFmpegMaterial )' in body
    assert 'm_pFFmpegMaterial = NULL' in body
    assert 'pBik->DestroyMaterial(' in body
assert 'NotifyBeginMoviePlayback()' in begin and 'NotifyEndMoviePlayback()' in close
assert 'NotifyEndMoviePlayback()' in begin # native invalid-material rollback
assert 'm_pFFmpegMaterial->Update();' in draw
assert re.search(r'if\s*\(\s*m_pFFmpegMaterial->IsFinishedPlaying\(\)\s*\)\s*\{\s*OnVideoOver\(\);\s*return 0;', draw)
assert 'DrawTexturedSubRect(' in draw and 'pRenderContext->Bind( m_pMaterial' in draw

# Compile the exact frame-admission block, including both provider branches.
draw_guard = draw[draw.index('{')+1:draw.index('// Sit in the "center"')]
stub = r'''
#include <cassert>
#include <cstring>
#include <cctype>
#define MAX_PATH 260
int Q_strnicmp(const char*a,const char*b,int n){for(int i=0;i<n;++i){int x=std::tolower((unsigned char)a[i]),y=std::tolower((unsigned char)b[i]);if(x!=y||!x)return x-y;}return 0;}
void Q_strncpy(char*d,const char*s,int n){if(n>0){std::strncpy(d,s,n-1);d[n-1]=0;}}
void Q_strncat(char*d,const char*s,int n){int len=(int)strlen(d);if(len<n)Q_strncpy(d+len,s,n-len);}
const char* V_GetFileExtension(const char*s){const char*dot=nullptr;for(;*s;++s){if(*s=='/'||*s=='\\')dot=nullptr;else if(*s=='.')dot=s+1;}return dot;}
void Q_StripExtension(const char*s,char*d,int n){Q_strncpy(d,s,n);const char*ext=V_GetFileExtension(d);if(ext)d[ext-d-1]=0;}
enum { BIKHANDLE_INVALID=-1 };
struct IBik { bool update=true;int calls=0;bool Update(int){++calls;return update;} } native;
IBik *bik=nullptr,*g_pBIK=nullptr;
struct Material { bool finished=false;bool update=false;int calls=0;bool Update(){++calls;return update;}bool IsFinishedPlaying(){return finished;} } ff;
struct VideoPanel { Material*m_pFFmpegMaterial=nullptr;int m_BIKHandle=BIKHANDLE_INVALID;void*m_pMaterial=nullptr;int over=0,stops=0;void OnVideoOver(){++over;}void StopPlayback(){++stops;}float DrawMovieFrame(); };
'''
cases = r'''
void check(const char*input,const char*expected){char out[MAX_PATH];ComposeBinkFilename(input,out,sizeof(out));assert(!strcmp(out,expected));}
int main(){
 check("intro","media/intro.bik");check("intro.bik","media/intro.bik");
#ifdef TERROR
 check("intro.mp4","media/intro.mp4");check("media/intro.mp4","media/intro.mp4");check("media/intro.bik","media/intro.bik");check("MEDIA\\intro.bik","MEDIA\\intro.bik");check("media/intro","media/intro.bik");
 VideoPanel p;p.m_pFFmpegMaterial=&ff;assert(p.DrawMovieFrame()==1&&ff.calls==1&&p.over==0);ff.finished=true;assert(p.DrawMovieFrame()==0&&p.over==1);p.m_pFFmpegMaterial=nullptr;
#else
 check("intro.mp4","media/intro.bik");VideoPanel p;
#endif
 assert(p.DrawMovieFrame()==0);p.m_BIKHandle=1;p.m_pMaterial=&native;assert(p.DrawMovieFrame()==0&&p.stops==1);g_pBIK=&native;assert(p.DrawMovieFrame()==1&&native.calls==1);native.update=false;assert(p.DrawMovieFrame()==0&&p.over>=1);
}
'''
with tempfile.TemporaryDirectory() as temp:
    path = Path(temp) / 'fixture.cpp'
    path.write_text(stub + '\n' + compose + '\nfloat VideoPanel::DrawMovieFrame(){' + draw_guard + '\nreturn 1;}\n' + cases)
    for terror in (False, True):
        exe = Path(temp) / ('terror.exe' if terror else 'legacy.exe')
        compiler = shutil.which('cl')
        if compiler:
            cmd = [compiler, '/nologo', '/EHsc', str(path), '/Fe:' + str(exe)] + (['/DTERROR'] if terror else [])
        else:
            compiler = shutil.which('g++') or shutil.which('clang++')
            assert compiler, 'C++ compiler unavailable'
            cmd = [compiler, '-std=c++17', str(path), '-o', str(exe)] + (['-DTERROR'] if terror else [])
            if 'clang' in Path(compiler).name.lower():
                cmd += ['-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH']
        subprocess.run(cmd, cwd=temp, check=True)
        subprocess.run([str(exe)], check=True)
print('PASS: provider guards, creation failure/teardown source contracts, EOF vs transient Update false, filename composition with and without TERROR')
