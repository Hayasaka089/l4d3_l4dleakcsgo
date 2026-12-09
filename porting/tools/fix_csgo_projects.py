from pathlib import Path
import shutil,re
N=Path(r'C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch')
O=Path(r'C:\Users\jeffe\Downloads\l4d3-peru\source-sdk-2013-master\src')
p=N/'launcher_main/launcher_main_terror.vpc'; t=p.read_text()
t=t.replace('$PreBuildEvent { $CommandLine "" }', '$PreBuildEvent\n {\n  $CommandLine "rem Terror launcher"\n }')
for c in ['Debug','Release']:
 t=t.replace(f'$General {{ $OutputDirectory "{c}_terror" $IntermediateDirectory "{c}_terror" }}', f'$General\n {{\n  $OutputDirectory "{c}_terror"\n  $IntermediateDirectory "{c}_terror"\n }}')
t=t.replace('-$File "$LIBPUBLIC/vstdlib.lib"','-$File "$LIBPUBLIC/vstdlib.lib"\n  -$File "$LIBPUBLIC/interfaces.lib"')
p.write_text(t)
# These are title-specific sources, not engine binaries. Their provenance stays
# in the manifest. The legacy launcher source is reference only.
shutil.copy2(O/'launcher_main/main.cpp',N/'porting/legacy/launcher_main.cpp')
out=N/'devtools/terror';out.mkdir(exist_ok=True)
shutil.copy2(O/'devtools/bin/vpc.exe',out/'vpc.exe')
# The newer generator is self-contained and understands modern project files.
# Probe it separately; the original CSGO generator is preserved.
print('Updated native launcher VPC; staged alternate VPC at devtools/terror/vpc.exe')
