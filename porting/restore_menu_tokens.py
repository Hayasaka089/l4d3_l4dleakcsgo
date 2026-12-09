"""Merge missing original localization and repair legacy menu token aliases.
Preserves existing values, language encodings and original source files.
"""
from pathlib import Path
import re,json
root=Path(__file__).resolve().parents[2]
legacy=Path('C:/Users/jeffe/Downloads/l4d3-peru/source-sdk-2013-master/src/devtools/terror')
def read(p):
 b=p.read_bytes();enc='utf-16' if b.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-8-sig'
 return b.decode(enc).replace('\r\n','\n'),enc
def pairs(s):return {k.lower():(k,v) for k,v in re.findall(r'^\s*"([^"\n]+)"\s+"((?:[^"\\\n]|\\.)*)"',s,re.M)}
aliases={
'L4D360UI_Credits':'L4D360UI_Extras_Credits',
'L4D360UI_Keyboard':'L4D360UI_KeyboardMouse',
'L4D360UI_Language':'L4D360UI_AudioOptions_Language',
'L4D360UI_QuickMatch_Scavenge_Tip':'L4D360UI_MainMenu_Scavenge_Tip',
'L4D360UI_QuickMatch_Tip_Disabled':'L4D360UI_MainMenu_QuickMatch_Tip_Disabled',
'L4D360UI_PlayerInformation_KickPlayer':'L4D360UI_Kick',
'L4D360UI_PlayerInformation_ViewGamerCard':'L4D360UI_ViewGamerCard',
'L4D360UI_PlayerInformation_ReviewPlayer':'L4D360UI_ReviewPlayer',
'L4D360UI_Kick_Description':'L4D360UI_KickPlayerList_Description',
'L4D360UI_LiveMatchCustomFilter_Campaign':'L4D360UI_Campaign',
'L4D360UI_LiveMatchCustomFilter_Difficulty':'L4D360UI_FoundPublicGames_Filter_Difficulty',
'L4D360UI_LiveMatchCustomFilter_Status':'L4D360UI_FoundPublicGames_Filter_GameStatus',
'L4D360UI_LiveMatchChooser_QuickMatch':'L4D360UI_QuickMatch',
'L4D360UI_LiveMatchChooser_CustomMatch':'L4D360UI_LiveMatchCustomFilter',
'L4D360UI_AudioOptions_Tooltip_Caption_Disabled':'L4D360UI_AudioOptions_Tooltip_Caption',
'L4D360UI_MainMenu_PlaySurvivalWithAnyone_Tip_Disabled':'L4D360UI_MainMenu_QuickMatch_Tip_Disabled',
'L4D360UI_MainMenu_PlayScavengeWithAnyone_Tip_Disabled':'L4D360UI_MainMenu_QuickMatch_Tip_Disabled',
'L4D360UI_MainMenu_PlayScavengeWithAnyone_Tip':'L4D360UI_MainMenu_Scavenge_Tip',
}
for old,new in [('hospital','C8'),('airport','C11'),('farm','C12'),('smalltown','C10')]:
 aliases['L4D360UI_Campaign_'+old]='L4D360UI_CampaignTitle_'+new
 for suffix in ['', '_Disabled']:aliases['L4D360UI_Campaign_Tooltip_'+old+suffix]='L4D360UI_CampaignTitle_'+new
for category in ['Campaigns','Infected','Items','Miscellaneous','Mutations','Scripts','Skins','Sounds','Survivors','UI','Weapons']:
 aliases['L4D360UI_Addons_Filter_Tags_'+category+'_Tip']='L4D360UI_Addons_Filter_Tags_'+category
for kind in ['Mode_Any','Mode_Coop','Mode_Custom','Mode_Scavenge','Mode_Survival','Mode_Versus','Players_One','Players_Four','Players_Eight']:
 aliases['L4D360UI_ModeSelect_Filter_'+kind+'_Tip']='L4D360UI_ModeSelect_Filter_'+kind
manual={
'L4D360UI_Options':('OPTIONS','OPCIONES'),
'L4D360UI_JoinGame':('Join Game','Unirse a la partida'),
'L4D360UI_Briefing':('Briefing','Informe de misión'),
'L4D360UI_Status':('Status','Estado'),
'L4D360UI_CustomCampaigns_FriendsTitle':('Custom Campaigns — Friends','Campañas personalizadas — Amigos'),
'L4D360UI_CustomCampaigns_SystemLinkTitle':('Custom Campaigns — Local Network','Campañas personalizadas — Red local'),
'L4D360UI_FoundGames_Join_Modded':('Join a game with add-ons.','Unirse a una partida con complementos.'),
'L4D360UI_Not_Joinable_Mod':('Required add-ons are unavailable.','Los complementos necesarios no están disponibles.'),
'L4D360UI_LiveMatchCustomFilter_Language':('Language','Idioma'),
'L4D360UI_LiveMatchCustomFilter_SearchForGames':('Search for Games','Buscar partidas'),
'L4D360UI_LiveMatchCustomFilter_Side':('Team','Equipo'),
'L4D360UI_MainMenu_JoinFriend':('Play with Friends','Jugar con amigos'),
'L4D360UI_MainMenu_JoinSysLink':('Local Network','Red local'),
'L4D360UI_MainMenu_Tooltip_JoinFriend':('Join a game with your friends.','Únete a una partida con tus amigos.'),
'L4D360UI_MainMenu_Tooltip_JoinFriend_Disabled':('No friend games are available.','No hay partidas de amigos disponibles.'),
'L4D360UI_MainMenu_Tooltip_JoinSysLink':('Find games on your local network.','Busca partidas en tu red local.'),
'L4D360UI_MainMenu_Tooltip_JoinSysLink_Disabled':('Local network games are unavailable.','Las partidas en red local no están disponibles.'),
'L4D360UI_MainMenu_EnableSplitScreen_Tip_Disabled':('Split screen is unavailable.','La pantalla dividida no está disponible.'),
'L4D360UI_MainMenu_DisableSplitScreen_Tip_Disabled':('Split screen is unavailable.','La pantalla dividida no está disponible.'),
'L4D360UI_PlayerInformation_PromoteToLeader':('Make Lobby Leader','Nombrar líder del lobby'),
'L4D360UI_PlayerInformation_SendFriendInvite':('Send Friend Request','Enviar solicitud de amistad'),
'L4D360UI_AddonMode_Select_Tooltip':('Select an add-on game mode.','Selecciona un modo de juego de un complemento.'),
'L4D360UI_VideoOptions_Tooltip_Gore_Disabled':('Gore settings cannot be changed right now.','No se puede cambiar la violencia gráfica en este momento.'),
'L4D360UI_Chapter_TrainTunnel':('The Subway','El metro'),
'L4D_AutoAim_Tip':('Adjust controller aim assistance.','Ajusta la ayuda de apuntado del mando.'),
'L4D_Vibration_Tip':('Adjust controller vibration.','Ajusta la vibración del mando.'),
}
for i in range(6):manual['L4D360UI_ControllerVibration'+str(i)]=(str(i*20)+'%',str(i*20)+'%')
for i in range(1,6):manual['L4D360UI_LookSensitivity'+str(i)]=(str(i),str(i))

report={};sourceFolders=['localization_before_dlc_merge','menu_resources/resource','retail_ui_install/resource','high_gore_update/resource']
for resource in [root/'game/left4dead3/resource',root/'l4d3-csgobranch/runtime/left4dead3/resource']:
 for p in resource.glob('l4d360ui_*.txt'):
  if p.name.startswith('l4d360ui_tu_'):continue
  language=p.stem.removeprefix('l4d360ui_');text,enc=read(p);catalog=pairs(text);additions={};origins={}
  # Recover original base AND DLC strings into the loaded base catalog. Missing
  # keys only; the separate DLC files can continue overriding their own values.
  for folder in sourceFolders:
   for name in [p.name,'l4d360ui_tu_'+language+'.txt','left4dead2_'+language+'.txt']:
    source=legacy/folder/name
    if not source.exists():continue
    for lower,(key,value) in pairs(read(source)[0]).items():
     if lower not in catalog and lower not in additions and lower!='language':
      additions[lower]=(key,value);origins[key]=str(source)
  catalog.update(additions)
  for other in resource.glob('*_'+language+'.txt'):
   if other!=p:catalog.update(pairs(read(other)[0]))
  for key,target in aliases.items():
   if key.lower() not in catalog and target.lower() in catalog:
    value=catalog[target.lower()][1];additions[key.lower()]=(key,value);catalog[key.lower()]=(key,value)
  for key,values in manual.items():
   if key.lower() not in catalog:
    value=values[1 if language in ['spanish','latam'] else 0];additions[key.lower()]=(key,value)
  if additions:
   position=text.rfind('}',0,text.rfind('}'));assert position>=0
   text=text[:position]+'\n\t\t// Restored original strings and legacy menu aliases.\n'+''.join('\t\t"%s"\t"%s"\n'%(key,value) for key,value in additions.values())+text[position:]
   p.write_text(text,encoding=enc,newline='\n')
  report[str(p.relative_to(root))]={'added':len(additions),'original_sources':origins}
(root/'l4d3-csgobranch/porting/restored_menu_tokens.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print('Files:',len(report),'tokens added:',sum(v['added'] for v in report.values()))
print('English:',[(k,v['added']) for k,v in report.items() if k.endswith('_english.txt')])
