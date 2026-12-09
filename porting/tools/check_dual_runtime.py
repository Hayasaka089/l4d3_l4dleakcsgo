"""Read-only project/runtime audit. Never builds, copies or starts the game."""
from pathlib import Path
import json
import re
import struct
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game'
NS = {'m': 'http://schemas.microsoft.com/developer/msbuild/2003'}

def machine(path):
    if not path.is_file():
        return 'missing'
    with path.open('rb') as stream:
        dos = stream.read(64)
        if len(dos) != 64 or dos[:2] != b'MZ':
            return 'invalid PE'
        stream.seek(struct.unpack_from('<I', dos, 60)[0])
        pe = stream.read(6)
    if len(pe) != 6 or pe[:4] != b'PE\0\0':
        return 'invalid PE'
    return {0x14c: 'Win32', 0x8664: 'x64'}.get(struct.unpack_from('<H', pe, 4)[0], 'unsupported machine')

solution = (ROOT / 'everything-terror.sln').read_text(encoding='utf-8-sig')
projects = re.findall(r'Project\("[^"\n]+"\) = "[^"\n]+", "([^"\n]+\.vcxproj)"', solution)
errors = []
for relative in projects:
    path = ROOT / relative.replace('\\', '/')
    tree = ET.parse(path)
    configs = {item.get('Include') for item in tree.findall('.//m:ProjectConfiguration', NS)}
    expected = {config + '|' + arch for config in ('Debug', 'Release') for arch in ('Win32', 'x64')}
    if not expected <= configs:
        errors.append({'project': relative, 'missing_configurations': sorted(expected - configs)})
for name in ('Directory.Build.props', 'Directory.Build.targets'):
    ET.parse(ROOT / name)

engine_modules = ['launcher', 'engine', 'tier0', 'vstdlib', 'filesystem_stdio',
                  'inputsystem', 'materialsystem', 'studiorender', 'datacache',
                  'vgui2', 'vguimatsurface', 'localize', 'vscript', 'soundsystem',
                  'soundemittersystem', 'scenefilecache']
report = {'projects_checked': len(projects), 'configuration_errors': errors, 'runtime': {}}
for arch in ('Win32', 'x64'):
    subdir = Path('x64') if arch == 'x64' else Path()
    paths = [GAME / ('left4dead3.exe' if arch == 'x64' else 'left4dead3_x86.exe')]
    paths += [GAME / 'bin' / subdir / (name + '.dll') for name in engine_modules]
    paths += [GAME / 'left4dead3/bin' / subdir / (name + '.dll') for name in ('client', 'server', 'matchmaking')]
    failures = {str(path.relative_to(GAME)): machine(path) for path in paths if machine(path) != arch}
    report['runtime'][arch] = {'required_modules': len(paths), 'missing_or_wrong_architecture': failures,
                               'core_files_complete': not failures}
report['compiled'] = False
report['launched'] = False
report['note'] = 'Core-file inventory only; completeness does not prove dependency closure or a working launch.'
output = ROOT / 'porting/dual_runtime_validation.json'
output.write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report, indent=2))
assert not errors, 'Some solution projects lack a required architecture configuration'
