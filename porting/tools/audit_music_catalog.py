"""Read local soundtrack metadata without modifying sound assets or running the game.

Retains duplicate KeyValues keys (rndwave, manifest entries, marker names).
Missing loose waves are not classified as missing assets: installed VPKs can
provide them. Playback and observer routing require separate verification.
"""
from pathlib import Path
import collections
import hashlib
import json
import re

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT.parent / 'game/left4dead3'


def parse(path):
    text = path.read_bytes().decode('utf-8-sig', errors='replace')
    tokens = re.findall(r'"(?:\\.|[^"\\])*"|//[^\n]*|[{}]|[^\s{}"]+', text)
    tokens = [t for t in tokens if not t.startswith('//')]
    position = 0

    def block(nested=False):
        nonlocal position
        pairs = []
        while position < len(tokens):
            key = tokens[position]
            position += 1
            if key == '}':
                if not nested:
                    raise ValueError(f'Unmatched close in {path}')
                return pairs
            if position >= len(tokens):
                raise ValueError(f'Missing value for {key} in {path}')
            value = tokens[position]
            position += 1
            if value == '{':
                value = block(True)
            else:
                value = value.strip('"')
            pairs.append((key.strip('"'), value))
        if nested:
            raise ValueError(f'Unclosed block in {path}')
        return pairs
    return block()


def value(pairs, key, default=''):
    return next((v for k, v in pairs if k.lower() == key.lower()), default)


def audit(game=GAME):
    manifest = parse(game / 'scripts/game_sounds_manifest.txt')
    entries = value(manifest, 'game_sounds_manifest', [])
    catalogs, events, music, overrides = [], {}, {}, []
    for key, name in entries:
        if key.lower() not in ('precache_file', 'preload_file'):
            continue
        path = game / name
        if not path.exists():
            catalogs.append(dict(file=name, loose_file=False))
            continue
        count = 0
        for event, pairs in parse(path):
            if not isinstance(pairs, list):
                continue
            previous = events.get(event.lower())
            if previous:
                overrides.append(dict(event=event, before=previous['file'], after=name))
            events[event.lower()] = dict(name=event, file=name)
            data = value(pairs, 'GameData', [])
            if not isinstance(data, list) or not data:
                continue
            count += 1
            wave = value(pairs, 'wave')
            waves = [wave] if wave else [v for k, v in value(pairs, 'rndwave', [])
                                       if k.lower() == 'wave' and isinstance(v, str)]
            music[event.lower()] = dict(name=event, file=name,
                track=value(data, 'MusicTrack'), autoqueue=value(data, 'MusicAutoQueue'),
                tagtrack=value(data, 'MusicTagTrack'), priority=value(data, 'MusicPriority'),
                parameters=value(data, 'MusicParameters'), master=value(data, 'MusicMaster'),
                divtags=value(data, 'MusicMasterDivTags'), markers=value(data, 'MusicMasterTags', []),
                waves=waves)
        catalogs.append(dict(file=name, loose_file=True, music_events=count,
                             sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
    tracks = {row['track'].lower() for row in music.values() if row['track']}
    missing_queue = [dict(event=row['name'], target=row['autoqueue']) for row in music.values()
                     if row['autoqueue'] and row['autoqueue'].lower() not in events]
    missing_master = [dict(event=row['name'], track=row['tagtrack']) for row in music.values()
                      if row['tagtrack'] and row['tagtrack'].lower() not in tracks]
    return dict(game=str(game), catalogs=catalogs, music_events=list(music.values()),
                tracks=dict(collections.Counter(row['track'] for row in music.values())),
                overrides=overrides, unresolved_autoqueues=missing_queue,
                unresolved_master_tracks=missing_master,
                limitations='Loose manifest/catalog inspection; mounted VPKs and runtime '
                            'scene transitions, audio output and observer behavior unverified.')


if __name__ == '__main__':
    report = audit()
    (ROOT / 'porting/logs/music_catalog_audit.json').write_text(
        json.dumps(report, indent=2), encoding='utf-8')
    print('Music events:', len(report['music_events']), 'tracks:', len(report['tracks']))
    print('Unresolved autoqueues:', report['unresolved_autoqueues'])
    print('Unresolved master tracks:', report['unresolved_master_tracks'])
