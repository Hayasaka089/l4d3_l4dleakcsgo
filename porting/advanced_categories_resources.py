from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
# Category captions, reset action, locked-category explanation, title suffix.
data={
'english':'Combat and equipment|Survivor health|World|Communication|Match and teams|Restore defaults|Match and teams requires a game lobby.|Modified',
'spanish':'Combate y equipo|Salud de supervivientes|Mundo|Comunicacion|Partida y equipos|Restablecer valores predeterminados|Partida y equipos requiere un lobby de partida.|Modificado',
'french':'Combat et équipement|Santé des survivants|Monde|Communication|Partie et équipes|Rétablir les valeurs par défaut|Partie et équipes nécessite un salon de partie.|Modifié',
'german':'Kampf und Ausrüstung|Überlebendengesundheit|Welt|Kommunikation|Partie und Teams|Standardwerte wiederherstellen|Partie und Teams benötigt eine Spiellobby.|Modifiziert',
'italian':'Combattimento ed equipaggiamento|Salute dei sopravvissuti|Mondo|Comunicazione|Partita e squadre|Ripristina valori predefiniti|Partita e squadre richiede una lobby di gioco.|Modificata',
'brazilian':'Combate e equipamento|Saúde dos sobreviventes|Mundo|Comunicação|Partida e equipes|Restaurar padrões|Partida e equipes requer uma sala de jogo.|Modificado',
'russian':'Бой и снаряжение|Здоровье выживших|Мир|Общение|Матч и команды|Восстановить настройки|Для матча и команд нужно игровое лобби.|Изменено',
'ukrainian':'Бій і спорядження|Здоров’я вцілілих|Світ|Спілкування|Матч і команди|Відновити типові значення|Для матчу й команд потрібне ігрове лобі.|Змінено',
'polish':'Walka i wyposażenie|Zdrowie ocalałych|Świat|Komunikacja|Mecz i drużyny|Przywróć domyślne|Mecz i drużyny wymagają lobby gry.|Zmodyfikowane',
'czech':'Boj a vybavení|Zdraví přeživších|Svět|Komunikace|Zápas a týmy|Obnovit výchozí|Zápas a týmy vyžadují herní lobby.|Upraveno',
'danish':'Kamp og udstyr|Overlevernes helbred|Verden|Kommunikation|Kamp og hold|Gendan standardindstillinger|Kamp og hold kræver en spillobby.|Ændret',
'dutch':'Gevecht en uitrusting|Gezondheid overlevenden|Wereld|Communicatie|Wedstrijd en teams|Standaardwaarden herstellen|Wedstrijd en teams vereist een spellobby.|Aangepast',
'finnish':'Taistelu ja varusteet|Selviytyjien terveys|Maailma|Viestintä|Ottelu ja joukkueet|Palauta oletukset|Ottelu ja joukkueet vaatii peliaulan.|Muokattu',
'swedish':'Strid och utrustning|Överlevarnas hälsa|Världen|Kommunikation|Match och lag|Återställ standardvärden|Match och lag kräver en spellobby.|Ändrad',
'norwegian':'Kamp og utstyr|Overlevernes helse|Verden|Kommunikasjon|Kamp og lag|Gjenopprett standardverdier|Kamp og lag krever en spillobby.|Endret',
'hungarian':'Harc és felszerelés|Túlélők egészsége|Világ|Kommunikáció|Meccs és csapatok|Alapértékek visszaállítása|A meccs és csapatok játéklobbit igényel.|Módosítva',
'romanian':'Luptă și echipament|Sănătatea supraviețuitorilor|Lume|Comunicare|Meci și echipe|Restabilește valorile implicite|Meciul și echipele necesită un lobby de joc.|Modificat',
'bulgarian':'Битка и екипировка|Здраве на оцелелите|Свят|Общуване|Мач и отбори|Възстанови стандартните|Мачът и отборите изискват игрово лоби.|Променено',
'greek':'Μάχη και εξοπλισμός|Υγεία επιζώντων|Κόσμος|Επικοινωνία|Αγώνας και ομάδες|Επαναφορά προεπιλογών|Ο αγώνας και οι ομάδες απαιτούν λόμπι παιχνιδιού.|Τροποποιημένο',
'turkish':'Çatışma ve ekipman|Hayatta kalanların sağlığı|Dünya|İletişim|Maç ve takımlar|Varsayılanları geri yükle|Maç ve takımlar için oyun lobisi gerekir.|Değiştirildi',
'japanese':'戦闘と装備|生存者の体力|ワールド|コミュニケーション|対戦とチーム|初期設定に戻す|対戦とチームにはゲームロビーが必要です。|変更済み',
'korean':'전투 및 장비|생존자 체력|세계|의사소통|경기 및 팀|기본값 복원|경기 및 팀 설정에는 게임 로비가 필요합니다.|수정됨',
'schinese':'战斗与装备|幸存者生命|世界|交流|比赛与队伍|恢复默认设置|比赛与队伍设置需要游戏大厅。|已修改',
'tchinese':'戰鬥與裝備|倖存者生命|世界|交流|比賽與隊伍|恢復預設設定|比賽與隊伍設定需要遊戲大廳。|已修改',
'thai':'การต่อสู้และอุปกรณ์|สุขภาพผู้รอดชีวิต|โลก|การสื่อสาร|แมตช์และทีม|คืนค่าเริ่มต้น|แมตช์และทีมต้องใช้ล็อบบี้เกม|แก้ไขแล้ว',
'vietnamese':'Chiến đấu và trang bị|Sức khỏe người sống sót|Thế giới|Giao tiếp|Trận đấu và đội|Khôi phục mặc định|Trận đấu và đội cần sảnh trò chơi.|Đã sửa đổi',
}
data['latam']=data['spanish'];data['portuguese']=data['brazilian'];data['koreana']=data['korean']
keys=['AdvancedCategory_Combat','AdvancedCategory_Health','AdvancedCategory_World','AdvancedCategory_Voice','AdvancedCategory_Lobby','AdvancedDefaults','AdvancedLobbyOnly','Lobby_Modified']
def load(p):
 raw=p.read_bytes(); enc='utf-16' if raw.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-8-sig' if raw.startswith(b'\xef\xbb\xbf') else 'utf-8'
 return raw.decode(enc),enc
for runtime in (root.parent/'game/left4dead3',root/'runtime/left4dead3'):
 folder=runtime/'resource/UI/l4d360ui';p=folder/'advancedgamesettings.res';s,enc=load(p)
 # Replace the obsolete page arrows with a category chooser; retain option controls.
 s=re.sub(r' "Btn(?:PrevPage|NextPage)"\s*\{[^{}]*\}\s*','',s)
 s=s.replace('"ypos" "315"','"ypos" "337"')
 at=s.rfind('}')
 s=s[:at]+'''
 "DrpCategory" { "ControlName" "DropDownMenu" "fieldName" "DrpCategory" "xpos" "c-215" "ypos" "82" "wide" "430" "tall" "20" "visible" "1" "enabled" "1" "navUp" "BtnBack" "navDown" "DrpCSSWeapons"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_AdvancedCategory_Combat" "style" "DropDownButton" "AllCaps" "1" "command" "FlmCategory" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmCategory" { "ControlName" "FlyoutMenu" "fieldName" "FlmCategory" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedcategory.res" "OnlyActiveUser" "1" }
 "LblLobbyOnly" { "ControlName" "Label" "fieldName" "LblLobbyOnly" "xpos" "c-215" "ypos" "277" "wide" "430" "tall" "26" "labelText" "#L4D360UI_AdvancedLobbyOnly" "font" "Default" "wrap" "1" "visible" "0" }
 "BtnDefaults" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDefaults" "xpos" "c-215" "ypos" "309" "wide" "430" "tall" "20" "labelText" "#L4D360UI_AdvancedDefaults" "AllCaps" "1" "style" "DefaultButton" "command" "Defaults" "navUp" "DrpCategory" "navDown" "BtnBack" }
''' +s[at:]
 p.write_bytes(s.encode(enc))
 fly='"AdvancedCategories"\n{\n "PnlBackground" { "ControlName" "Panel" "fieldName" "PnlBackground" "wide" "310" "tall" "105" "paintbackground" "1" "paintborder" "1" }\n'
 for i,key in enumerate(keys[:5]):
  fly+=f' "Btn{i}" {{ "ControlName" "L4D360HybridButton" "fieldName" "Btn{i}" "xpos" "0" "ypos" "{i*20}" "wide" "305" "tall" "20" "visible" "1" "enabled" "1" "labelText" "#L4D360UI_{key}" "style" "FlyoutMenuButton" "AllCaps" "1" "command" "Category{i}" "navUp" "Btn{(i-1)%5}" "navDown" "Btn{(i+1)%5}" "OnlyActiveUser" "1" }}\n'
 (folder/'dropdownadvancedcategory.res').write_text(fly+'}\n',encoding='utf-8')
 for p in (runtime/'resource').glob('l4d360ui_*.txt'):
  lang=p.stem.removeprefix('l4d360ui_').removeprefix('tu_'); assert lang in data,lang
  s,enc=load(p);at=s.rfind('}');at=s.rfind('}',0,at);assert at>=0
  addition=''.join(f'\n\t\t"L4D360UI_{k}" "{v}"' for k,v in zip(keys,data[lang].split('|')))+'\n'
  p.write_bytes((s[:at]+addition+s[at:]).encode(enc))
print('Categories, lobby lock, defaults button and modified-title suffix localized in both resource trees.')
