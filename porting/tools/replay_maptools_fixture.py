"""Re-bake the same isolated unlit BSP, retaining every prior product."""
from pathlib import Path
import argparse
import shutil
import json
import time
import map_build_pipeline as pipeline
from benchmark_maptools_v4 import lighting_payloads

p=argparse.ArgumentParser()
p.add_argument('--directory',type=Path,required=True)
p.add_argument('--dll',type=Path,required=True)
p.add_argument('--label',required=True)
p.add_argument('--reference',default='baseline_1.bsp')
args=p.parse_args()
folder=args.directory.resolve()
tools=folder/'tools/bin'
bsp=folder/'fixture.bsp'
pipeline.TOOLS=tools
pipeline.RESOURCE_MODE='background'
shutil.copy2(args.dll,tools/'vrad_dll.dll')
shutil.copy2(folder/'unlit.bsp',bsp)
command=[str(tools/'vrad.exe'),'-both','-final','-low','-threads','2','-bounce','100','-extrasky','4','-staticpropsamplescale','4','-StaticPropLighting','-StaticPropPolys','-textureshadows','-lights',str(folder/'fixture.rad'),'-game',str(pipeline.GAME),str(bsp)]
start=time.perf_counter()
rc=pipeline.run_stage(command,folder/(args.label+'.log'),2)
assert rc==0 and pipeline.lighting_valid(bsp)
output=folder/(args.label+'.bsp')
shutil.copy2(bsp,output)
a=lighting_payloads(folder/args.reference)
b=lighting_payloads(output)
equal={k:a[k]==b[k] for k in a}
result={'label':args.label,'sha256':pipeline.digest(args.dll),'wall_seconds':time.perf_counter()-start,
        **pipeline.LAST_STAGE_METRICS,'identical_payloads':equal,'all_equal':all(equal.values()),
        'different_byte_counts':{k:sum(x!=y for x,y in zip(a[k],b[k])) for k in a if a[k]!=b[k]}}
pipeline.save(folder/(args.label+'.json'),result)
print(json.dumps(result),flush=True)
assert result['all_equal'],'Lighting output differs'
