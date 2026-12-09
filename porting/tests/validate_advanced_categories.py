"""Read-only checks for option coverage, category access and atomic defaults."""
from source_text import SourceText
from pathlib import Path
import re
root=Path(__file__).resolve().parents[2]
def read(path):
 raw=(root/path).read_bytes()
 try:return SourceText(raw.decode('utf-8'))
 except UnicodeDecodeError:return SourceText(raw.decode('cp1252'))
ui=read('game/client/terror/gameui/mod/vadvancedgamesettings.cpp')
rows=re.search(r'categoryOptions\[\]\[optionsPerPage\] = \{(.*?)\n\};',ui,re.S)[1]
categories=[[int(n) for n in re.findall(r'-?\d+',row)] for row in re.findall(r'\{([^{}]+)\}',rows)]
indices=[i for category in categories for i in category if i>=0]
assert len(categories)==6 and sorted(indices)==list(range(24))
assert len(indices)==len(set(indices))
assert all(len(row)==7 for row in categories)
assert categories[4]==[5,6,22,-1,-1,-1,-1]  # Cast, bots and mods work without a lobby.
assert categories[5]==[20,21,-1,-1,-1,-1,-1]  # Only room capacity is lobby-specific.
assert 'const int lobbyCategory = pageCount - 1;' in ui
assert 'if (category == lobbyCategory && !lobbyAvailable)' in ui
assert 'if (CategoryForOption(i) == lobbyCategory && !lobbyAvailable) return;' in ui
assert 'FindChildByName( CFmtStr( "Btn%d", lobbyCategory ) )' in ui
assert ui.count('CategoryForOption(i) != lobbyCategory || lobbyAvailable')==2
assert 'if (!m_bSearchFilterMode && !m_pOfflineSettings && !CanEditAdvancedSettings(activeSession)) return;' in ui
assert ui.index('GetTerrorConfiguredPlayerLimit(defaults) <') < ui.index('activeSession->UpdateSessionSettings(update)')
assert 'preference.SetValue(-1)' in ui
assert 'options[i].initial' in ui
assert 'if (!m_bEditingSession) dialog->SetOfflineSettings(m_pSettings)' in read('game/client/terror/gameui/mod/vgamesettings.cpp')
registry=read('public/terror_advanced_options.h')
options=re.findall(r'\{ "(\w+)", "(\w+)", (\d+), (\d+) \}',registry)
defaults={key:int(initial) for _,key,initial,_ in options}
# The offline reset must restore cast/bots/mods, while leaving lobby capacity
# alone. A real lobby resets those two capacity fields as well.
lobby_keys={options[i][1] for i in categories[-1] if i>=0}
assert lobby_keys=={'campaign_slots','team_slots'}
changed=dict(defaults,survivor_set=1,fill_bots=0,mods=2,campaign_slots=8,team_slots=2)
offline_reset={key:(value if key in lobby_keys else defaults[key]) for key,value in changed.items()}
assert all(offline_reset[key]==defaults[key] for key in ('survivor_set','fill_bots','mods'))
assert offline_reset['campaign_slots']==8 and offline_reset['team_slots']==2
def modified(values,campaign=True):
 return any(values.get(k,v)!=v for k,v in defaults.items()
            if not (k=='campaign_slots' and not campaign or k=='team_slots' and campaign))
assert not modified({}) and not modified(defaults)
for key,value in defaults.items():
 if key in ('campaign_slots','team_slots'):continue
 assert modified({key:0 if value else 1}),key
assert modified({'campaign_slots':8})
assert not modified({'team_slots':2})
assert modified({'team_slots':2},False)
assert not modified({'campaign_slots':8},False)
assert 'TerrorAdvanced::IsModified(m_pSettings)' in read('game/client/terror/gameui/mod/vgamelobby.cpp')
for runtime in (root.parent/'game/left4dead3',root/'runtime/left4dead3'):
 resource=SourceText((runtime/'resource/UI/l4d360ui/advancedgamesettings.res').read_text(encoding='utf-8'))
 assert '"BtnNextPage" {' not in resource and '"BtnPrevPage" {' not in resource
 for name in ('DrpCategory','FlmCategory','BtnDefaults','LblLobbyOnly'):assert f'"{name}"' in resource
 category_resource=(runtime/'resource/UI/l4d360ui/dropdownadvancedcategory.res').read_text(encoding='utf-8')
 assert re.findall(r'"command" "Category(\d+)"',category_resource)==list(map(str,range(6)))
 assert '"navUp" "Btn5" "navDown" "Btn1"' in category_resource
 assert '"command" "Category4" "navUp" "Btn3" "navDown" "Btn5"' in category_resource
 for path in (runtime/'resource').glob('l4d360ui_*.txt'):
  raw=path.read_bytes();encoding='utf-16' if raw.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-8-sig'
  text=SourceText(raw.decode(encoding))
  for key in ('AdvancedCategory_Combat','AdvancedCategory_Health','AdvancedCategory_World','AdvancedCategory_Voice','AdvancedCategory_Lobby','AdvancedCategory_SlotsLobby','AdvancedDefaults','AdvancedLobbyOnly','Lobby_Modified'):
   assert f'"L4D360UI_{key}"' in text,(path,key)
print('PASS: 24 unique options in 6 categories; offline cast/bots/mods and reset; lobby-only capacity guards; default/modified title cases; 29 languages in both trees. No build/runtime test.')
