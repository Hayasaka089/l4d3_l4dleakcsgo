from pathlib import Path
import tempfile,subprocess
r=Path.cwd();blocks=[]
for name in ['vertexlitgeneric_dx9_helper.cpp','infected_dx9_helper.cpp']:
 s=(r/'materialsystem/stdshaders'/name).read_bytes().decode('latin1');a=s.index('// Snapshot construction');a=s.index('if ( pShaderAPI )',a);i=s.index('{',a);z=i+1;depth=1
 while depth:
  depth+=(s[z]=='{')-(s[z]=='}');z+=1
 blocks.append(s[a:z])
fixture='#include <cassert>\n#define TERROR 1\nenum{FLOAT_RENDERPARM_TERROR_WORLD_PIXEL};struct API{int reads=0,writes=0;float GetFloatRenderingParameter(int){++reads;return 1;}void SetPixelShaderConstant(int,const float*v){++writes;assert(v[0]==1);}};\n'
for i,b in enumerate(blocks):fixture+='void bind'+str(i)+'(API*pShaderAPI){'+b+'}\n'
fixture+='int main(){API api;bind0(nullptr);bind1(nullptr);bind0(&api);bind1(&api);assert(api.reads==2&&api.writes==2);}\n'
with tempfile.TemporaryDirectory(prefix='shader_snapshot_',dir=r/'porting/tests') as d:
 p=Path(d);(p/'test.cpp').write_text(fixture);(p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n');v=subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,capture_output=True,text=True);print(v.stdout+v.stderr);assert v.returncode==0
print('PASS: production bindings tolerate snapshot null API and bind Minecraft only during dynamic rendering')
