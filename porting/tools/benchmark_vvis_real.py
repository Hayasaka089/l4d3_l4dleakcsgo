from pathlib import Path
import sys,json,shutil,struct,time
sys.path.insert(0,'l4d3-csgobranch/porting/tools');import map_build_pipeline as p
root=p.ROOT;work=root/'porting/compiler_optimization_v2/vvis_real';tools=work/'tools/bin';tools.mkdir(parents=True,exist_ok=True)
for s in p.TOOLS.iterdir():
 if s.is_file() and s.suffix.lower() in ('.exe','.dll','.fgd'):shutil.copy2(s,tools/s.name)
p.TOOLS=tools;p.RESOURCE_MODE='background';source=root/'porting/l4d2_maps/sources/c1m1_hotel.bsp';prt=source.with_suffix('.prt');bsp=work/'hotel_visibility_test.bsp';shutil.copy2(prt,bsp.with_suffix('.prt'));out=[];payloads=[]
for label,dll in [('baseline',root/'porting/compiler_optimization_v2/vvis_baseline.dll'),('optimized',root/'utils/vvis/build_maptools/x64/Release/vvis_dll.dll')]:
 shutil.copy2(source,bsp);shutil.copy2(dll,tools/'vvis_dll.dll');t=time.perf_counter();code=p.run_stage([str(tools/'vvis.exe'),'-low','-threads','4','-game',str(p.GAME),str(bsp)],work/(label+'.log'),4);assert code==0;data=bsp.read_bytes();o,n,v,c=struct.unpack_from('<4i',data,8+4*16);assert n>0;payloads.append(data[o:o+n]);out.append({'version':label,'seconds':time.perf_counter()-t,**p.LAST_STAGE_METRICS,'dll_sha256':p.digest(dll)})
report={'runs':out,'visibility_bytes_equal':payloads[0]==payloads[1],'map':'c1m1_hotel copied fixture','installed':False};p.save(work/'results.json',report);print(json.dumps(report),flush=True);assert report['visibility_bytes_equal']
