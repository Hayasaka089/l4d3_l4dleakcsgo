"""Exercise the actual emitter selection functions with small in-memory banks.

Requires VS2022 Community. No game assets are modified or deployed.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "soundemittersystem/soundemittersystembase.cpp").read_text(encoding="latin1")
start = source.index("void CSoundEmitterSystemBase::EnsureAvailableSlotsForGender(")
end = source.index("bool CSoundEmitterSystemBase::GetParametersForSound(", start)
functions = source[start:end]
prefix = r'''
#include <vector>
#include <cassert>
#include <cstdio>
#define Assert assert
#define Msg std::printf
#define MAX_SOUND_SEED_VALUE 63
enum gender_t { GENDER_NONE, GENDER_MALE, GENDER_FEMALE };
struct SoundFile { gender_t gender; bool available; };
template<class T> struct CUtlVector {
    std::vector<T> values;
    int Count() const { return static_cast<int>(values.size()); }
    void AddToTail(T value) { values.push_back(value); }
    T& operator[](int index) { return values[index]; }
};
struct TestRandom { int RandomInt(int low, int) { return low; } } randomSource;
TestRandom *randomStream = &randomSource;
struct CSoundEmitterSystemBase {
    void EnsureAvailableSlotsForGender(SoundFile*, int, gender_t);
    int FindBestSoundForGender(SoundFile*, int, gender_t, int&);
};
'''
tests = r'''
int main() {
    CSoundEmitterSystemBase emitter;
    SoundFile neutral[] = {{GENDER_NONE, true}, {GENDER_NONE, true}};
    int seed = 0;
    int selected = emitter.FindBestSoundForGender(neutral, 2, GENDER_MALE, seed);
#ifdef TERROR
    assert(selected >= 0 && selected < 2 && seed > 0);
    seed = 0;
    assert(emitter.FindBestSoundForGender(neutral, 2, GENDER_FEMALE, seed) >= 0);
    neutral[0].available = neutral[1].available = false;
    seed = 0;
    assert(emitter.FindBestSoundForGender(neutral, 2, GENDER_MALE, seed) >= 0);
#else
    assert(selected == -1); // Original CS behavior remains unchanged.
#endif
    SoundFile mixed[] = {{GENDER_NONE, true}, {GENDER_MALE, true}, {GENDER_FEMALE, true}};
    seed = 0;
    assert(emitter.FindBestSoundForGender(mixed, 3, GENDER_MALE, seed) == 1);
    seed = 0;
    assert(emitter.FindBestSoundForGender(mixed, 3, GENDER_FEMALE, seed) == 2);
    seed = 0;
    assert(emitter.FindBestSoundForGender(mixed, 3, GENDER_NONE, seed) == 0);
    seed = 0;
    assert(emitter.FindBestSoundForGender(nullptr, 0, GENDER_MALE, seed) == -1);
    SoundFile onlyFemale[] = {{GENDER_FEMALE, true}};
    seed = 0;
    assert(emitter.FindBestSoundForGender(onlyFemale, 1, GENDER_MALE, seed) == -1);
    std::puts("sound gender regression checks passed");
}
'''
with tempfile.TemporaryDirectory(prefix="terror_sound_", dir=ROOT / "porting/tests") as folder:
    work = Path(folder)
    (work / "selection.cpp").write_text(prefix + functions + tests, encoding="latin1")
    setup = Path("C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat")
    for configuration in ("terror", "original"):
        define = "/DTERROR" if configuration == "terror" else ""
        command = work / "check.cmd"
        command.write_text(
            f'@echo off\ncall "{setup}" >nul\n'
            f'cl /nologo /EHsc /std:c++17 {define} selection.cpp /Fe:check.exe\n'
            'if errorlevel 1 exit /b 1\ncheck.exe\n', encoding="ascii"
        )
        subprocess.run(["cmd.exe", "/d", "/c", str(command)], cwd=work, check=True)
        print(configuration, "passed")
