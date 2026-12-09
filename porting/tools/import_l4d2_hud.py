"""Stage the installed L4D2 retail UI in the existing style root only.
Survivor cards and loading UI are maintained by their dedicated importers.
Do not replace the main menu, gameplay scripts or base-game assets.
"""
from pathlib import Path
import hashlib,json,re
from audit_l4d2_script_corpus import ROOT, LAYERS, read_pack
from import_l4d1_hud import decode_vfont, font_blocks, section

STEAM = Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
GAME = ROOT.parent/'game/left4dead3'
DEST = GAME/'resource/hudstyles/l4d2'
REF = ROOT/'porting/reference/l4d2_ui_steam'
# Files consumed by implemented HUD/viewport owners; do not mount obsolete
# editor panels, main menu or unrelated GameUI layouts wholesale.
HUD = '''abilitytimerhud pzdamagerecordpanel finalemeter frustrationmeter infectedvoip
progressbar hudscavengetimer hudscavengeprogress hudscriptedmode hudsurvivaltimer targetid
votehud zombieteamdisplayplayer boomerhealth chargerhealth hunterhealth jockeyhealth smokerhealth
spitterhealth tankhealth zombiehealthleft_large zombiehealthleft_small'''.split()
UI = '''hudghostpanel leavingareawarning zombiepanel zombieintropanel scoreboard scoreboardsurvivor
scoreboardinfectedplayer teammenu survivorteammenu infectedteammenu teamfullmenu
survivorteammenuavailable survivorteammenubot survivorteammenuhuman versusmoderesults
versusmodescoreboard versusmodescoreboard_survivor versusmodescoreboard_infected
versusmodescoreboard_tiebreak fullscreenversusmodescoreboard fullscreenversusmoderesults
survivalmodescoreboard survivalmodescoreboardentry fullscreensurvivalmodescoreboard
transitionstatssurvivor transitionstatssurvivorhighlight transitionstatssurvivorplayer
transitionstatssurvivorteam pzendgamepanel spectator spectatorinfected spectatorsurvivor deathinfected'''.split()
FILES = {f'resource/ui/hud/{n}.res' for n in HUD}|{f'resource/ui/{n}.res' for n in UI}|{'resource/clientscheme.res','resource/l4d360uischeme.res','scripts/hudlayout.res','scripts/hudanimations.txt'}

def main():
    sources={}
    for layer in LAYERS:
        directory=STEAM/layer
        entries=read_pack(directory/'pak01_dir.vpk',lambda p:p in FILES)
        for rel in FILES:
            loose=directory/rel
            if loose.is_file(): entries[rel]=loose.read_bytes()
        sources.update({rel:(layer,data) for rel,data in entries.items()})
    assert FILES==sources.keys(), sorted(FILES-sources.keys())
    manifest={}
    fonts=('futurot','toolbox','tg','tgb','halflife2','stubble-bold')
    for name in fonts:
        original=decode_vfont((STEAM/'left4dead2/resource'/(name+'.vfont')).read_bytes())
        assert original==(GAME/'resource'/(name+'.ttf')).read_bytes(),name
    for rel,(layer,raw) in sorted(sources.items()):
        ref=REF/layer/rel;ref.parent.mkdir(parents=True,exist_ok=True);ref.write_bytes(raw)
        data=raw
        if rel in ('resource/clientscheme.res','resource/l4d360uischeme.res'):
            # Keep retail face/size/range/condition blocks exactly. The verified
            # decrypted TTF paths are the only font registration adaptation.
            for name in fonts:
                data=re.sub(rb'(?i)resource/'+name.encode()+rb'\.vfont',('resource/'+name+'.ttf').encode(),data)
            assert font_blocks(raw)==font_blocks(data)
        if rel == 'resource/ui/spectatorinfected.res':
            data=re.sub(rb'(?i)\.\.[\\/]vgui[\\/]ghost_title_bg',b'hud/l4d2/ghost_title_bg',data)
        target=DEST/rel;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
        manifest[rel]={'layer':layer,'retail_sha256':hashlib.sha256(raw).hexdigest(),'installed_sha256':hashlib.sha256(data).hexdigest()}
    (ROOT/'porting/l4d2_style_import.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
    print('Imported',len(manifest),'L4D2 HUD/layout/scheme resources; six font files verified, main menu untouched.')

if __name__=='__main__': main()
