from pathlib import Path
import ctypes,time,json,hashlib,struct,shutil
from ctypes import wintypes
root=Path(__file__).resolve().parents[2];base=root/'porting/l4d2_maps';name='c1m1_hotel';tools=root/'runtime/maptools/bin';game=root.parent/'game/left4dead3';vmf=base/'sources/c1m1_hotel.vmf';log=base/'logs/c1m1_hotel.vrad.log'
import subprocess
shutil.copy2(log,base/'backup/c1m1_hotel_before_hotel_only.vrad.log')
(base/'queue_status.json').write_text(json.dumps({'status':'finishing_hotel_only','maps':[name],'resume_requires_user':True,'started':time.time()},indent=2))
cmd=[str(tools/'vrad.exe'),'-hdr','-final','-StaticPropLighting','-StaticPropPolys','-textureshadows','-bounce','100','-extrasky','4','-staticpropsamplescale','4','-game',str(game),str(vmf.with_suffix('.bsp'))]
with log.open('wb') as f: code=subprocess.run(cmd,cwd=tools,stdout=f,stderr=subprocess.STDOUT).returncode
assert code==0,code
ms=json.loads((base/'manifest.json').read_text());m=next(m for m in ms if m['name']==name);vmf=Path(m['vmf']);bsp=vmf.with_suffix('.bsp');data=bsp.read_bytes();assert data[:4]==b'VBSP';assert hashlib.sha256(vmf.read_bytes()).hexdigest()==m['prepared_sha256']
for i in (8,53):
 o,n,v,c=struct.unpack_from('<4i',data,8+i*16);assert n>0 and o+n<=len(data)
stages=[]
for tool in ('vbsp','vvis','vrad'):
 log=base/'logs'/(name+'.'+tool+'.log');s=log.read_text(encoding='latin1').lower();assert 'elapsed' in s and '**** leaked ****' not in s and 'fatal error' not in s
 stages.append({'tool':tool,'exit_code':0,'failed':False,'log':str(log),'verification':'completed elapsed log; VRAD process exit checked directly'})
vrad=root/'runtime/maptools/bin/vrad_dll.dll';assert hashlib.sha256(vrad.read_bytes()).hexdigest()=='050a18473d248523e59277a7cec785e9ab43da0ae3bd40819a470c4184410821'
target=root.parent/'game/left4dead3/maps'/bsp.name;backup=base/'backup'/('hotel_only_'+time.strftime('%Y%m%d-%H%M%S'));backup.mkdir(parents=True)
if target.exists():shutil.copy2(target,backup/target.name)
shutil.copy2(bsp,target);assert hashlib.sha256(target.read_bytes()).digest()==hashlib.sha256(data).digest()
rs=json.loads((base/'compile_results.json').read_text());rs=[r for r in rs if r['map']!=name];rs.append({'map':name,'status':'compiled','stages':stages,'prepared_sha256':m['prepared_sha256'],'vrad_sha256':hashlib.sha256(vrad.read_bytes()).hexdigest(),'bsp':str(target),'completed':time.time(),'bsp_sha256':hashlib.sha256(data).hexdigest(),'visual_validation':'pending'})
(base/'compile_results.json').write_text(json.dumps(rs,indent=2));state={'status':'paused_by_user','completed_map':name,'finished':time.time(),'resume_requires_user':True};(base/'queue_status.json').write_text(json.dumps(state,indent=2));(base/'progress.json').write_text(json.dumps(state,indent=2));print('Hotel verified, installed, paused.',flush=True)
