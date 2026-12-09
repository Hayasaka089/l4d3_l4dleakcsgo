"""Exercise the production numbered lookup with sparse retail families and reloads."""
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
source = (root / 'game/shared/terror/DamageCutoutManager.cpp').read_text(encoding='utf-8')
client = (root / 'game/client/terror/c_infected.cpp').read_text(encoding='utf-8')


def extract(text, signature):
    start = text.index(signature)
    pos = text.index('{', start)
    depth = 1
    end = pos + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


assert 'm_DefinitionIndex[number] = data.m_Definitions.AddToTail( definition );' in source
assert 'FindKey( key )' in source
assert 'm_DefinitionIndex[i] = -1' in extract(source, 'void CDamageCutoutData::Purge()')
assert 'm_DefinitionIndex[i] = -1' in extract(source, 'CDamageCutoutData::CDamageCutoutData()')

trace = extract(client, 'void TraceTerrorCorpseMelee(')
impact = extract(client, 'void ImpactTerrorInfectedCorpse(')
for func in (trace, impact):
    assert '!TerrorHighGore()' in func
    assert 'hdr->numbones() > MAXSTUDIOBONES' in func
    assert func.index('hdr->numbones() > MAXSTUDIOBONES') < func.index('SampleTerrorWoundPose(')
assert '!preciseAccepted && !TerrorCorpseHitNearRetainedSurface( bestDistance, removedDistance )' in impact
assert 'const bool exact = h == preciseHitbox && distance <= 4.0f;' in impact

families = []
scripts = root.parent / 'game/left4dead3/scripts'
for suffix in ('', '_l4d1', '_female', '_female_l4d1', '_ceda', '_laughriot'):
    path = scripts / f'damagecutout{suffix}.txt'
    # CEDA deliberately has many commented-out stock definitions.
    contents = path.read_text(encoding='utf-8-sig', errors='replace')
    contents = re.sub(r'/\*.*?\*/', '', contents, flags=re.S)
    ids = [int(n) for n in re.findall(r'(?im)^\s*"DamageCutout(\d+)"', contents)]
    assert ids and all(1 <= n <= 50 for n in ids), path
    families.append(ids)
    print(path.name, 'entries', len(ids), 'unique', len(set(ids)))

fixture = r'''
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <random>
#include <vector>
#define ARRAYSIZE(a) (sizeof(a)/sizeof(a[0]))
enum { MAX_DAMAGE_CUTOUT_NUMBER=50 };
struct DamageCutoutDefinition_t { int m_nNumber, marker; };
template<class T> struct Vec : std::vector<T> {
    bool IsValidIndex(int n) const { return n>=0 && n<int(this->size()); }
    void Purge() { this->clear(); }
    int AddToTail(const T& val) { this->push_back(val); return int(this->size())-1; }
};
struct KV { void deleteThis() {} };
struct CDamageCutoutData {
    KV* m_pScript;
    Vec<DamageCutoutDefinition_t> m_Definitions;
    Vec<int> m_HalfBodyWounds;
    int m_DefinitionIndex[51];
    CDamageCutoutData();
    void Purge();
    const DamageCutoutDefinition_t* GetDefinition(int number) const;
    void Load(const std::vector<int>& ids) {
        Purge();
        // The real loader iterates 1..50 and FindKey returns the first peer.
        for(int number=1;number<=50;++number) {
            for(int i=0;i<int(ids.size());++i) if(ids[i]==number) {
                m_DefinitionIndex[number]=m_Definitions.AddToTail({number,i});
                break;
            }
        }
    }
};
''' + '\n'.join(extract(source, s) for s in (
    'CDamageCutoutData::CDamageCutoutData()',
    'void CDamageCutoutData::Purge()',
    'const DamageCutoutDefinition_t *CDamageCutoutData::GetDefinition(')) + r'''
void check(CDamageCutoutData& data,const std::vector<int>& ids) {
    data.Load(ids);
    for(int number=-5;number<=55;++number) {
        const auto* actual=data.GetDefinition(number);
        int expected=-1;
        if(number>0 && number<=50) for(int i=0;i<int(ids.size());++i) if(ids[i]==number) { expected=i; break; }
        assert(bool(actual)==(expected>=0));
        if(actual) assert(actual->m_nNumber==number && actual->marker==expected);
    }
    data.Purge();
    for(int i=0;i<=51;++i) assert(!data.GetDefinition(i));
}
int main() {
    CDamageCutoutData data;
    for(int i=0;i<=51;++i) assert(!data.GetDefinition(i));
''' + '\n'.join('    check(data, {' + ','.join(map(str, ids)) + '});' for ids in families) + r'''
    std::mt19937 rng(42);
    for(int n=0;n<2000;++n) {
        std::vector<int> ids;
        for(int k=0;k<int(n%83);++k) ids.push_back(int(rng()%61)-5);
        check(data,ids);
    }
    std::puts("PASS: six script families; 2000 randomized sparse/duplicate/reload fixtures; 122366 numbered lookups plus purge checks");
}
'''
setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
with tempfile.TemporaryDirectory(prefix='cutout_lookup_') as folder:
    work = Path(folder)
    (work / 'probe.cpp').write_text(fixture, encoding='ascii')
    cmd = work / 'check.cmd'
    cmd.write_text(f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\ncl /nologo /EHsc /std:c++17 /O2 probe.cpp /Fe:probe.exe\nif errorlevel 1 exit /b 1\nprobe.exe\n')
    result = subprocess.run(['cmd.exe', '/d', '/c', str(cmd)], cwd=work, capture_output=True, text=True)
    print(result.stdout + result.stderr)
    raise SystemExit(result.returncode)
