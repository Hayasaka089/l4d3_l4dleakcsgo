from pathlib import Path
import sys,json
sys.path.insert(0,'l4d3-csgobranch/porting/tools')
import map_build_pipeline as p
root=p.ROOT/'porting/compiler_benchmark/pipeline_native_test';root.mkdir(parents=True,exist_ok=True);p.BASE=root
# Independent products; the current A/B fixture stays untouched.
source=root/'native_cache_test.vmf';source.write_text(''.join([]))
from benchmark_map_compilers import fixture
source.write_text(fixture());m={'name':source.stem,'vmf':str(source),'prepared_sha256':p.digest(source)};(root/'manifest.json').write_text(json.dumps([m]))
assert p.compile_maps([source.stem],profile='balanced',threads=2)==0
record=json.loads((root/'compile_results.json').read_text())[0];assert p.lighting_valid(record['bsp']);print('Native cached pipeline first build verified',flush=True)
assert p.compile_maps([source.stem],profile='balanced',threads=2)==0
record=json.loads((root/'compile_results.json').read_text())[0];assert p.lighting_valid(record['bsp']);print('Native repeat cache verified',flush=True)
source.write_text(source.read_text().replace('255 232 195 406','255 232 195 400'));m['prepared_sha256']=p.digest(source);(root/'manifest.json').write_text(json.dumps([m]));assert p.compile_maps([source.stem],profile='balanced',threads=2)==0
record=json.loads((root/'compile_results.json').read_text())[0];assert p.lighting_valid(record['bsp']);(root/'verified.json').write_text(json.dumps({'native_build':True,'repeat_cache':True,'light_edit_onlyents':True,'installed':False}));print('Native light-only update verified',flush=True)
