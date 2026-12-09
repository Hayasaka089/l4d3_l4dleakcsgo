"""Read-only CRC-checked inspection of installed retail sound catalogs and samples."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from repair_terror_audio_content import VPK, definitions

STEAM = Path('C:/Program Files (x86)/Steam/steamapps/common')
L4D2 = STEAM / 'Left 4 Dead 2'
L4D1 = STEAM / 'left 4 dead'


def catalog(game, folders):
    archives = [VPK(game / folder / 'pak01_dir.vpk') for folder in folders
                if (game / folder / 'pak01_dir.vpk').is_file()]
    if not archives:
        return archives, {}
    banks = {}
    for archive in archives:
        for name in archive.entries:
            if name.startswith('scripts/game_sounds') and name.endswith('.txt') and 'music' in name:
                banks.setdefault(name, archive)
    result = {}
    for name, archive in banks.items():
        for event, data in definitions(archive.read(name)).items():
            result.setdefault(event.decode('latin1'), (name, data))
    return archives, result


def main():
    versions = [(L4D2, ['update', 'left4dead2_dlc3', 'left4dead2_dlc2', 'left4dead2_dlc1', 'left4dead2']),
                (L4D1, ['left4dead'])]
    cues = ('Tank', 'TankMidpoint', 'TankBrothers', 'WitchRage', 'WitchRageBride', 'WitchAttack', 'WitchBurning',
            'Down', 'BleedingOut', 'BleedingOutEnd', 'SurvivorDeath', 'SurvivorDeathHit', 'HunterPounce',
            'SmokerDrag', 'SmokerChoke', 'VomitInTheFace', 'SpitterBurn', 'JockeyRide', 'ChargerSmash', 'ChargerSlam',
            'MissionStart', 'CheckPointIntro', 'LeavingSafety', 'SafeRoom', 'ScenarioWin', 'ScenarioLose',
            'FinaleStart', 'FinalBattle', 'SurvivalStart', 'ScavengeRoundStart', 'ScavengeRoundEnd',
            'ScavengeLevel_01', 'ScavengeLevel_10', 'Zombat_Intro_1', 'ZombatIntro_L4D1')
    for game, folders in versions:
        archives, events = catalog(game, folders)
        if not archives:
            print(game.name, 'retail VPK unavailable; L4D1 cues mounted in L4D2 DLC remain auditable')
            continue
        print(game.name, len(events), 'events', len(archives), 'archives')
        classic = ('Down_L4D1', 'DownHit_L4D1', 'BleedingOut_L4D1', 'BleedingOutEnd_L4D1',
                   'SurvivorDeath_L4D1', 'SurvivorDeathHit_L4D1', 'SafeRoom_L4D1', 'ScenarioWin_L4D1',
                   'ScenarioLose_L4D1', 'FinalBattle_L4D1', 'Zombat_L4D1', 'Zombat2_L4D1', 'Zombat3_L4D1')
        alerts = tuple(name + 'Alert' + suffix for name in ('Hunter','Smoker','Boomer','Spitter','Jockey','Charger')
                       for suffix in ('','Far','Close'))
        for cue in cues + classic + alerts:
            key = ('event.' + cue).lower()
            if key not in events:
                continue
            bank, data = events[key]
            data = re.sub(rb'//[^\r\n]*', b'', data)
            waves = re.findall(rb'"wave"\s*"([^"]+)"', data, re.I)
            metadata = re.findall(rb'"(MusicTrack|MusicParameters|MusicMaster|MusicAutoQueue|MusicFadeOut|MusicTagTrack)"\s*"([^"]+)"', data, re.I)
            for wave in waves:
                sample = 'sound/' + wave.decode('latin1').lstrip('*#@><^)}$!?~').lower()
                assert any(sample in archive.entries for archive in archives) or any((game/folder/sample).is_file() for folder in folders), (cue, sample)
            print(cue, bank, dict((k.decode(), v.decode()) for k,v in metadata), len(waves), 'waves')
        if game == L4D2:
            for cue in ('Tank', 'WitchRage', 'Down', 'SurvivorDeath', 'ChargerSmash', 'ChargerSlam', 'SpitterBurn', 'SurvivalStart', 'ScavengeLevel_01', 'ScavengeLevel_10'):
                assert ('event.'+cue).lower() in events, cue
            for cue in classic + alerts:
                assert ('event.'+cue).lower() in events, cue
            for cue in ('Hunter','Smoker','Boomer','Spitter','Jockey','Charger'):
                for suffix in ('','Far','Close'):
                    data = re.sub(rb'//[^\r\n]*', b'', events[('event.'+cue+'Alert'+suffix).lower()][1])
                    assert re.search(rb'"MusicTrack"\s*"'+(cue+'Alert').encode()+rb'"', data, re.I), (cue,suffix)
        print('Versus candidates:', ', '.join(name for name in events if 'versus' in name))
        print('Scavenge candidates:', ', '.join(name for name in events if 'scavenge' in name))
        print('Opening candidates:', ', '.join(name for name in events if 'missionstart' in name or 'checkpointintro' in name or 'leavingsafety' in name))
        print('Classic candidates:', ', '.join(name for name in events if 'l4d1' in name))
        print('Alert candidates:', ', '.join(name for name in events if 'alert' in name))


if __name__ == '__main__':
    main()
