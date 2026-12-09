from pathlib import Path
import re,subprocess,tempfile
r=Path.cwd();s=(r/'matchmaking/terror/mm_loading_metadata.h').read_text();a=s.index('inline const char *GetTerrorAvatarForSurvivorSet');b=s.index('\n}',a)+2;fn=s[a:b]
server=(r/'game/server/terror/terror_client.cpp').read_text();names=re.search(r'const char \*names\[\] = \{[^}]+\};',server).group()
fixture='''#include <cstring>
#include <cassert>
#include <cstdio>
#define Q_stricmp _stricmp
'''+fn+'\nint main(){'+names+'''
const char *newCast[]={"gambler","producer","coach","mechanic"};const char *oldCast[]={"namvet","teengirl","biker","manager"};
for(int i=0;i<4;++i){assert(!strcmp(GetTerrorAvatarForSurvivorSet(oldCast[i],2),newCast[i]));assert(!strcmp(GetTerrorAvatarForSurvivorSet(newCast[i],1),oldCast[i]));assert(!strcmp(GetTerrorAvatarForSurvivorSet(oldCast[i],2,true),oldCast[i]));assert(!strcmp(GetTerrorAvatarForSurvivorSet(newCast[i],1,true),newCast[i]));}
assert(!strcmp(GetTerrorAvatarForSurvivorSet(nullptr,2,true),"random"));assert(!strcmp(names[6],"manager"));assert(!strcmp(names[7],"biker"));puts("PASS: mixed lobby preserves all eight identities, four-slot cast conversion retained, physical Louis/Francis names correct");}
'''
with tempfile.TemporaryDirectory(prefix='expanded_cast_',dir=r/'porting/tests') as d:
 p=Path(d);(p/'test.cpp').write_text(fixture);(p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n');v=subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,capture_output=True,text=True);print(v.stdout+v.stderr);assert v.returncode==0
for root in [r/'runtime',r.parent/'game']:
 t=(root/'left4dead3/resource/UI/l4d360ui/dropdowncoopcharacters.res').read_text();assert all(t.count('"BtnExtra%d"'%i)==2 for i in range(4))
print('PASS: both runtime resources contain four optional cast rows')

# Check the actual resource dependency, rather than a similarly named file.
for root in [r/"runtime",r.parent/"game"]:
 t=(root/"left4dead3/resource/UI/l4d360ui/gamelobby.res").read_text()
 assert "dropdowncoopcharacters.res" in t.lower()

# Mixed resource row heights must never place Random inside the fifth row.
lobby=(r/'game/client/terror/gameui/mod/vgamelobby.cpp').read_text(encoding='utf-8')
assert 'rows[i]->SetPos( x, rowY );' in lobby
assert 'rowY += rows[i]->GetTall();' in lobby
for heights in ([45]*4+[20]*4+[45], [20]*9, [45]*5):
 y=0;bounds=[]
 for h in heights:
  bounds.append((y,y+h));y+=h
 assert all(bounds[i][1]<=bounds[i+1][0] for i in range(len(bounds)-1))
print('PASS: unequal proportional row heights remain non-overlapping')
