"""Read-only checks of Hard Rain map geometry and multiplayer entrance wiring."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
MAPS = Path('C:/Users/GUSTAVO POLONIO/Downloads/left_4_dead_2__decompiled_maps-master/left_4_dead_2__decompiled_maps-master')


def entities(path):
    text = path.read_text(errors='replace')
    for match in re.finditer(r'(?m)^entity\s*\n\{', text):
        start = text.index('{', match.start())
        end, depth = start + 1, 1
        while depth:
            depth += (text[end] == '{') - (text[end] == '}')
            end += 1
        yield dict(re.findall(r'"([^"\n]+)"\s+"([^"\n]*)"', text[start:end]))


first = list(entities(MAPS / 'c4m1_milltown_a_d.vmf'))
second = list(entities(MAPS / 'c4m2_sugarmill_a_d.vmf'))
exit = next(e for e in first if e.get('classname') == 'info_changelevel'
            and e.get('map') == 'c4m2_sugarmill_a')
assert exit['landmark'] == 'landmark_c4m1'
arrival = next(e for e in second if e.get('classname') == 'info_landmark'
               and e.get('targetname') == exit['landmark'])
departure = next(e for e in first if e.get('classname') == 'info_landmark'
                 and e.get('targetname') == exit['landmark'])
xyz = lambda entity: tuple(map(float, entity['origin'].split()))
delta = tuple(b - a for a, b in zip(xyz(departure), xyz(arrival)))
assert delta == (-256.0, -128.0, 0.25)
# The original supplied log restores e.g. (3808,-1639,263) at
# (3552,-1767,263), matching the x/y landmark displacement exactly.
assert (3808 + delta[0], -1639 + delta[1]) == (3552, -1767)
assert not any(e.get('classname') in ('info_player_start', 'info_player_coop', 'info_survivor_spawn') for e in second)
assert not any(e.get('classname') in ('info_changelevel', 'trigger_changelevel')
               and e.get('map') == 'c4m2_sugarmill_a' for e in second)

nav = (ROOT / 'game/server/terror/terror_nav_mesh.cpp').read_text()
trigger = (ROOT / 'game/server/triggers.cpp').read_bytes().decode('latin1').replace('\r\n', '\n')
anchor = nav.split('static CBaseEntity *FindInitialCheckpointAnchor()', 1)[1].split('void TerrorNavMesh::UpdateCheckpoints', 1)[0]
assert 'static char s_transitionDestination[MAX_PATH]' in nav
assert 'static char s_transitionLandmark[MAX_PATH]' in nav
assert 'TheDirector->WasInTransition()' in anchor
assert '!Q_stricmp( s_transitionDestination, STRING( gpGlobals->mapname ) )' in anchor
assert 'gEntList.FindEntityByName( NULL, s_transitionLandmark )' in anchor
assert anchor.index('s_transitionLandmark[0]') < anchor.index('CBaseEntity *transition = NULL')
checkpoint = trigger.split('void InfoChangelevel::CheckpointThink()', 1)[1].split('\n#endif', 1)[0]
assert checkpoint.index('TerrorSetTransitionLandmark( STRING( m_map ), STRING( m_landmark ) );',
                        checkpoint.index('m_bChanging = true')) < checkpoint.index('TheDirector->OnBeginChangeLevel')
assert 'TerrorSetTransitionLandmark( map, !Q_stricmp( map, STRING( m_map ) ) ? STRING( m_landmark ) : NULL )' in checkpoint
assert '#ifdef TERROR\n#include "terror/TerrorPlayer.h"' in trigger
print('Passed real c4m1/c4m2 entrance identity, landmark delta/log correspondence, missing fallback entities and destination/state-guarded multiplayer landmark wiring. No compiler or game invoked; item persistence and runtime placement remain unverified.')
