"""Audit existing mounted event resources and their registration."""
from pathlib import Path
import re
import json
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "porting/tools"))
from audit_l4d2_script_corpus import read_pack

runtime = ROOT.parent / "game/left4dead3"
names = {"resource/" + n + ".res" for n in (
    "gameevents", "serverevents", "modevents")}
targets = {"player_connect_full", "round_start", "difficulty_changed",
           "boomer_exploded", "vote_started", "vote_passed", "vote_failed"}
removed = {"boomer_vomit_hit", "molotov_detonate", "survival_setup_time",
           "player_gesture", "vote_options",
           "vote_cast", "player_stats_updated", "gameui_activated", "gameui_hidden"}


def events(payload):
    source = payload.decode("latin1")
    tokens = re.findall(r'//[^\r\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|[{}]|[^\s{}"]+', source, re.S)
    tokens = [t for t in tokens if not t.startswith(("//", "/*"))]
    depth = 0
    result = set()
    for i, token in enumerate(tokens):
        if token == "{":
            if depth == 1:
                result.add(tokens[i-1].strip('"'))
            depth += 1
        elif token == "}":
            depth -= 1
    assert depth == 0
    return result


mounted = {}
origin = {}
for match in re.finditer(r'^\s*game\s+"([^"]+)"', (runtime / "gameinfo.txt").read_text(), re.M):
    path = Path(match[1].replace("|gameinfo_path|", str(runtime) + "/"))
    if path.suffix == ".vpk":
        files = read_pack(path, lambda key: key in names)
    else:
        files = {n: (path / n).read_bytes() for n in names if (path / n).is_file()}
    for name, payload in sorted(files.items()):
        found = events(payload)
        print(path, name, len(found), sorted(found & targets))
        mounted.setdefault(name, found)
        origin.setdefault(name, path)

engine = (ROOT / "engine/GameEventManager.cpp").read_text(encoding="latin1")
server = (ROOT / "game/server/gameinterface.cpp").read_text(encoding="latin1")
client = (ROOT / "game/client/cdll_client_int.cpp").read_text(encoding="latin1")
assert "RegisterTerrorCoreEvents();" not in client
assert "RegisterTerrorLegacyEvents();" not in server
assert not (ROOT / "game/shared/terror/terror_compat_events.h").exists()
assert 'LoadEventsFromFile( "resource/serverevents.res" )' in engine
assert 'LoadEventsFromFile( "resource/modevents.res" )' in server
assert 'LoadEventsFromFile("resource/terror_survival_events.res")' in server
loads = ["resource/serverevents.res", "resource/gameevents.res", "resource/modevents.res"]
assert all(n in mounted for n in loads), loads
print("Effective registered event files:", [(n, len(mounted[n])) for n in loads])
registered = set().union(*(mounted[n] for n in loads))
print("Missing targeted events:", sorted(targets - registered))

# The update VPK is the real Steam file (and must win over the older base VPK).
assert origin["resource/modevents.res"].as_posix().lower().endswith("/update/pak01_dir.vpk")
for obsolete in ("resource/modevents.res", "resource/l4d2_modevents.res",
                 "scripts/portal_taunt_events.res"):
    assert not (runtime / obsolete).exists(), obsolete
assert not (ROOT / "game/client/terror/resource/terror_survival_events.res").exists()
assert not (ROOT / "game/server/terror/portal_taunt_events.res").exists()
assert targets <= registered, targets - registered
assert not (removed & registered), sorted(removed & registered)

# L4D3's private event resource preserves Survival medals and the existing
# local achievement-load notification. Neither belongs to the retail
# mutation catalog; do not count them toward retail callback coverage.
survival_events = runtime / "resource/terror_survival_events.res"
assert survival_events.is_file(), survival_events
private_events = events(survival_events.read_bytes())
assert private_events == {"terror_survival_record", "achievement_info_loaded"}, private_events
private_source = survival_events.read_text(encoding="latin1")
local_event = re.search(r'"achievement_info_loaded"\s*\{([^}]+)\}', private_source).group(1)
assert re.findall(r'"([^"]+)"\s*"([^"]+)"', local_event) == [("local", "1")]
assert "achievement_info_loaded" not in registered
achievement_manager = (ROOT / "game/shared/achievementmgr.cpp").read_text(encoding="latin1")
nakama = (ROOT / "game/shared/terror/Nakama/Nakama.cpp").read_text(encoding="latin1")
assert 'LoadEventsFromFile( "resource/terror_survival_events.res" )' in achievement_manager
for producer in (achievement_manager, nakama):
    assert re.search(r'CreateEvent\(\s*"achievement_info_loaded"\s*\).*?FireEventClientSide\(\s*event\s*\)', producer, re.S)
survival_mode = (ROOT / "game/server/terror/Director/DirectorSurvivalMode.cpp").read_text(encoding="latin1")
achievement_source = (ROOT / "game/shared/terror/achievements_terror.cpp").read_text(encoding="latin1")
assert '"terror_survival_record"' in survival_mode
assert 'ListenForGameEvent( "terror_survival_record" )' in achievement_source

# Strict retail policy: no unsupported events are emitted by the TERROR
# implementations. Shared SDK emitters are protected for non-TERROR games.
for file, unsupported in {
    "game/server/terror/TerrorPlayer.cpp": ("boomer_vomit_hit", "player_gesture"),
    "game/shared/terror/Abilities/Vomit.cpp": ("boomer_vomit_hit",),
    "game/shared/terror/weapons/l4d_throwables.cpp": ("molotov_detonate",),
    "game/server/terror/Director/DirectorSurvivalMode.cpp": ("survival_setup_time",),
    "game/client/terror/hud/VoteHud.cpp": ("vote_cast",),
}.items():
    source = (ROOT / file).read_text(encoding="latin1")
    for name in unsupported:
        assert not re.search(r'"' + name + r'"', source), (file, name)
for file, name in (("game/server/vote_controller.cpp", "vote_cast"),
                   ("game/server/vote_controller.cpp", "vote_options"),
                   ("game/client/cdll_client_int.cpp", "gameui_activated"),
                   ("game/client/cdll_client_int.cpp", "gameui_hidden"),
                   ("game/client/c_vote_controller.cpp", "vote_cast")):
    source = (ROOT / file).read_text(encoding="latin1")
    assert re.search(r'#ifndef TERROR\s+.*?"' + name + r'"', source, re.S), (file, name)

# Audit *every* catalogued mutation's OnGameEvent_* functions, not just Tank
# Run. This reuses the CRC-checked original corpus and requires no game run.
inventory = subprocess.run(
    [sys.executable, str(ROOT / "porting/tests/check_retail_mutation_corpus.py")],
    cwd=ROOT, check=True, capture_output=True, text=True,
)
modes = json.loads(inventory.stdout)["modes"]
registered_modes = {name: mode for name, mode in modes.items() if mode["catalog"]}
missing_callbacks = {
    name: sorted(set(mode["callbacks"]) - registered)
    for name, mode in registered_modes.items()
    if set(mode["callbacks"]) - registered
}
assert not missing_callbacks, missing_callbacks
print(f"PASS: {len(registered_modes)} retail mutation modes covered; official Steam "
      "event files mounted; private Survival and local achievement extensions registered separately")
