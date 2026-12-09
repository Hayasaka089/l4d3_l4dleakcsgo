from pathlib import Path
import shutil,re
N=Path(r'C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch')
O=Path(r'C:\Users\jeffe\Downloads\l4d3-peru\source-sdk-2013-master\src')
p=N/'game/server/server_terror.vpc';t=p.read_text();t='$Macro SRVSRCDIR "."\n'+t;p.write_text(t)
p=N/'launcher/launcher_terror.vpc';t=p.read_text();t='$Macro OUTBINNAME "launcher"\n'+t;p.write_text(t)
for side in ['client','server']:
 p=N/f'game/{side}/{side}_terror.vpc';t=p.read_text()
 t=t.replace('$(ProjectDir)..\\..\\..\\game\\left4dead3.exe','$(ProjectDir)..\\..\\runtime\\left4dead3.exe')
 t=t.replace('$(ProjectDir)..\\..\\..\\game\\left4dead3','$(ProjectDir)..\\..\\runtime\\left4dead3')
 t=t.replace('$(ProjectDir)..\\..\\..\\game','$(ProjectDir)..\\..\\runtime')
 p.write_text(t)
for rel in ['public/engine/ienginelobbyvoice.h','matchmaking/terror/mm_loading_metadata.h']:
 src=O/rel;dst=N/rel
 if src.is_file() and not dst.exists():dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst)
print('Updated server source macro, DLL name, debugger paths and voice header.')
