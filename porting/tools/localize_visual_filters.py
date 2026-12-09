"""Translate descriptive filter names; retain proper names and technical labels."""
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[2]
# IDs 1..37 match TerrorVisualFilters.cpp. Names such as Dreampop and Dither
# Punk remain recognizable catalog titles rather than invented translations.
ROWS={
'english':'Black and white|Dreampop|Old West|Graphic|Headache|Afterlife|8-bit|Watercolor|Dungeon|Void|Pop poster|1960|Dither punk|Cool|Warm|Vibrant|Noir|Blorange|Sepia|Vintage|Beasts|Terminated|Gridlocked|Blacklight|Desert fog|Blood|Inferno|Fire|Trinity|Pusher|Demons|Drugzone|Moonlight|Mike Klubnika',
'spanish':'Blanco y negro|Dreampop|Viejo Oeste|Grafico|Dolor de cabeza|Mas alla|8 bits|Acuarela|Mazmorra|Vacio|Cartel pop|1960|Dither punk|Frio|Calido|Vibrante|Noir|Azul y naranja|Sepia|Antiguo|Bestias|Exterminado|Cuadricula|Luz negra|Niebla del desierto|Sangre|Infierno|Fuego|Trinidad|Pusher|Demonios|Zona de drogas|Luz de luna|Mike Klubnika',
'french':'Noir et blanc|Dreampop|Far West|Graphique|Mal de tête|Au-delà|8 bits|Aquarelle|Donjon|Vide|Affiche pop|1960|Dither punk|Froid|Chaud|Éclatant|Noir|Bleu et orange|Sépia|Rétro|Bêtes|Exterminé|Quadrillage|Lumière noire|Brume du désert|Sang|Enfer|Feu|Trinité|Pusher|Démons|Zone de drogue|Clair de lune|Mike Klubnika',
'german':'Schwarzweiß|Dreampop|Wilder Westen|Grafisch|Kopfschmerzen|Jenseits|8-Bit|Aquarell|Kerker|Leere|Pop-Plakat|1960|Dither punk|Kühl|Warm|Lebendig|Noir|Blau und Orange|Sepia|Vintage|Bestien|Ausgelöscht|Gitternetz|Schwarzlicht|Wüstennebel|Blut|Inferno|Feuer|Dreifaltigkeit|Pusher|Dämonen|Drogenzone|Mondlicht|Mike Klubnika',
'italian':'Bianco e nero|Dreampop|Vecchio West|Grafico|Mal di testa|Aldilà|8 bit|Acquerello|Sotterraneo|Vuoto|Poster pop|1960|Dither punk|Freddo|Caldo|Vivace|Noir|Blu e arancione|Seppia|Vintage|Bestie|Sterminato|Griglia|Luce nera|Nebbia del deserto|Sangue|Inferno|Fuoco|Trinità|Pusher|Demoni|Zona stupefacente|Chiaro di luna|Mike Klubnika',
'brazilian':'Preto e branco|Dreampop|Velho Oeste|Gráfico|Dor de cabeça|Além-vida|8 bits|Aquarela|Masmorra|Vazio|Pôster pop|1960|Dither punk|Frio|Quente|Vibrante|Noir|Azul e laranja|Sépia|Retrô|Feras|Exterminado|Grade|Luz negra|Névoa do deserto|Sangue|Inferno|Fogo|Trindade|Pusher|Demônios|Zona de drogas|Luar|Mike Klubnika',
'russian':'Чёрно-белый|Dreampop|Дикий Запад|Графика|Головная боль|Загробный мир|8 бит|Акварель|Подземелье|Пустота|Поп-плакат|1960|Dither punk|Холод|Тепло|Насыщенность|Нуар|Синий и оранжевый|Сепия|Винтаж|Звери|Уничтожение|Сетка|Ультрафиолет|Пустынный туман|Кровь|Пекло|Огонь|Троица|Pusher|Демоны|Наркозона|Лунный свет|Mike Klubnika',
'ukrainian':'Чорно-білий|Dreampop|Дикий Захід|Графіка|Головний біль|Потойбіччя|8 біт|Акварель|Підземелля|Порожнеча|Поп-плакат|1960|Dither punk|Холод|Тепло|Насиченість|Нуар|Синій і помаранчевий|Сепія|Вінтаж|Звірі|Знищення|Сітка|Ультрафіолет|Пустельний туман|Кров|Пекло|Вогонь|Трійця|Pusher|Демони|Наркозона|Місячне світло|Mike Klubnika',
'polish':'Czerń i biel|Dreampop|Dziki Zachód|Grafika|Ból głowy|Zaświaty|8 bitów|Akwarela|Loch|Pustka|Plakat pop|1960|Dither punk|Chłód|Ciepło|Żywe kolory|Noir|Niebieski i pomarańczowy|Sepia|Retro|Bestie|Eksterminacja|Siatka|Ultrafiolet|Pustynna mgła|Krew|Piekło|Ogień|Trójca|Pusher|Demony|Strefa narkotyków|Blask księżyca|Mike Klubnika',
'czech':'Černobílý|Dreampop|Divoký západ|Grafika|Bolest hlavy|Posmrtný život|8 bitů|Akvarel|Žalář|Prázdnota|Popový plakát|1960|Dither punk|Chlad|Teplo|Syté barvy|Noir|Modrá a oranžová|Sépie|Retro|Bestie|Vyhlazení|Mřížka|Ultrafialové světlo|Pouštní mlha|Krev|Peklo|Oheň|Trojice|Pusher|Démoni|Drogová zóna|Měsíční svit|Mike Klubnika',
'danish':'Sort-hvid|Dreampop|Det vilde vesten|Grafisk|Hovedpine|Efterlivet|8-bit|Akvarel|Fangehul|Tomrum|Popplakat|1960|Dither punk|Kølig|Varm|Livlig|Noir|Blå og orange|Sepia|Vintage|Bæster|Udslettet|Gitter|Sort lys|Ørkentåge|Blod|Inferno|Ild|Treenighed|Pusher|Dæmoner|Narkozone|Måneskin|Mike Klubnika',
'dutch':'Zwart-wit|Dreampop|Wilde Westen|Grafisch|Hoofdpijn|Hiernamaals|8-bit|Aquarel|Kerker|Leegte|Popposter|1960|Dither punk|Koel|Warm|Levendig|Noir|Blauw en oranje|Sepia|Vintage|Beesten|Uitgeroeid|Raster|Blacklight|Woestijnmist|Bloed|Inferno|Vuur|Drie-eenheid|Pusher|Demonen|Drugszone|Maanlicht|Mike Klubnika',
'finnish':'Mustavalkoinen|Dreampop|Villi länsi|Graafinen|Päänsärky|Tuonpuoleinen|8-bittinen|Vesiväri|Tyrmä|Tyhjyys|Popjuliste|1960|Dither punk|Viileä|Lämmin|Eloisa|Noir|Sininen ja oranssi|Seepia|Vintage|Pedot|Tuhottu|Ruudukko|Mustavalo|Aavikkosumu|Veri|Helvetti|Tuli|Kolminaisuus|Pusher|Demonit|Huumealue|Kuutamo|Mike Klubnika',
'swedish':'Svartvitt|Dreampop|Vilda västern|Grafiskt|Huvudvärk|Livet efter döden|8-bit|Akvarell|Fängelsehåla|Tomrum|Popaffisch|1960|Dither punk|Kall|Varm|Livfull|Noir|Blått och orange|Sepia|Vintage|Bestar|Utplånad|Rutnät|Svartljus|Ökendimma|Blod|Inferno|Eld|Treenighet|Pusher|Demoner|Drogzon|Månsken|Mike Klubnika',
'norwegian':'Svart-hvitt|Dreampop|Det ville vesten|Grafisk|Hodepine|Etterlivet|8-bit|Akvarell|Fangehull|Tomrom|Popplakat|1960|Dither punk|Kjølig|Varm|Livlig|Noir|Blått og oransje|Sepia|Vintage|Beist|Utslettet|Rutenett|Svartlys|Ørkentåke|Blod|Inferno|Ild|Treenighet|Pusher|Demoner|Narkosone|Måneskinn|Mike Klubnika',
'hungarian':'Fekete-fehér|Dreampop|Vadnyugat|Grafikus|Fejfájás|Túlvilág|8 bites|Vízfesték|Kazamata|Üresség|Popposzter|1960|Dither punk|Hideg|Meleg|Élénk|Noir|Kék és narancs|Szépia|Retró|Bestiák|Megsemmisítve|Rács|Fekete fény|Sivatagi köd|Vér|Pokol|Tűz|Szentháromság|Pusher|Démonok|Drogzóna|Holdfény|Mike Klubnika',
'romanian':'Alb-negru|Dreampop|Vestul Sălbatic|Grafic|Durere de cap|Viața de apoi|8 biți|Acuarelă|Temniță|Vid|Afiș pop|1960|Dither punk|Rece|Cald|Vibrant|Noir|Albastru și portocaliu|Sepia|Retro|Bestii|Exterminat|Grilă|Lumină neagră|Ceață deșertică|Sânge|Infern|Foc|Trinitate|Pusher|Demoni|Zonă de droguri|Lumina lunii|Mike Klubnika',
'bulgarian':'Черно-бяло|Dreampop|Дивият запад|Графичен|Главоболие|Отвъден свят|8 бита|Акварел|Подземие|Празнота|Поп плакат|1960|Dither punk|Студен|Топъл|Наситен|Ноар|Синьо и оранжево|Сепия|Ретро|Зверове|Унищожен|Мрежа|Ултравиолет|Пустинна мъгла|Кръв|Ад|Огън|Троица|Pusher|Демони|Наркозона|Лунна светлина|Mike Klubnika',
'greek':'Ασπρόμαυρο|Dreampop|Άγρια Δύση|Γραφικό|Πονοκέφαλος|Μετά θάνατον|8-bit|Νερομπογιά|Μπουντρούμι|Κενό|Ποπ αφίσα|1960|Dither punk|Ψυχρό|Θερμό|Ζωντανό|Νουάρ|Μπλε και πορτοκαλί|Σέπια|Ρετρό|Τέρατα|Εξόντωση|Πλέγμα|Μαύρο φως|Ομίχλη ερήμου|Αίμα|Κόλαση|Φωτιά|Τριάδα|Pusher|Δαίμονες|Ζώνη ναρκωτικών|Σεληνόφως|Mike Klubnika',
'turkish':'Siyah beyaz|Dreampop|Vahşi Batı|Grafik|Baş ağrısı|Öteki dünya|8-bit|Sulu boya|Zindan|Boşluk|Pop poster|1960|Dither punk|Soğuk|Sıcak|Canlı|Noir|Mavi ve turuncu|Sepya|Nostaljik|Canavarlar|Yok edilmiş|Izgara|Siyah ışık|Çöl sisi|Kan|Cehennem|Ateş|Üçlü|Pusher|İblisler|Uyuşturucu bölgesi|Ay ışığı|Mike Klubnika',
'japanese':'白黒|Dreampop|西部劇|グラフィック|頭痛|死後の世界|8ビット|水彩|地下牢|虚無|ポップポスター|1960|Dither punk|寒色|暖色|鮮やか|ノワール|青とオレンジ|セピア|ビンテージ|獣|終焉|格子|ブラックライト|砂漠の霧|血|地獄|炎|三位一体|Pusher|悪魔|ドラッグゾーン|月光|Mike Klubnika',
'korean':'흑백|Dreampop|서부극|그래픽|두통|사후 세계|8비트|수채화|지하 감옥|공허|팝 포스터|1960|Dither punk|차가움|따뜻함|선명함|누아르|파랑과 주황|세피아|빈티지|야수|종결|격자|블랙라이트|사막 안개|피|지옥|불|삼위일체|Pusher|악마|약물 구역|달빛|Mike Klubnika',
'schinese':'黑白|Dreampop|狂野西部|漫画|头痛|来世|8位|水彩|地牢|虚空|流行海报|1960|Dither punk|冷色|暖色|鲜艳|黑色电影|蓝橙色|棕褐色|复古|野兽|终结|网格|黑光|沙漠迷雾|鲜血|地狱|火焰|三位一体|Pusher|恶魔|迷幻地带|月光|Mike Klubnika',
'tchinese':'黑白|Dreampop|狂野西部|漫畫|頭痛|來世|8位元|水彩|地牢|虛空|流行海報|1960|Dither punk|冷色|暖色|鮮豔|黑色電影|藍橙色|棕褐色|復古|野獸|終結|網格|黑光|沙漠迷霧|鮮血|地獄|火焰|三位一體|Pusher|惡魔|迷幻地帶|月光|Mike Klubnika',
'thai':'ขาวดำ|Dreampop|ตะวันตกเก่า|กราฟิก|ปวดหัว|โลกหลังความตาย|8 บิต|สีน้ำ|คุกใต้ดิน|ความว่างเปล่า|โปสเตอร์ป๊อป|1960|Dither punk|เย็น|อุ่น|สดใส|นัวร์|ฟ้าและส้ม|ซีเปีย|วินเทจ|สัตว์ร้าย|สิ้นสุด|ตาราง|แสงดำ|หมอกทะเลทราย|เลือด|นรก|ไฟ|ตรีเอกานุภาพ|Pusher|ปีศาจ|เขตยาเสพติด|แสงจันทร์|Mike Klubnika',
'vietnamese':'Đen trắng|Dreampop|Miền Tây hoang dã|Đồ họa|Đau đầu|Kiếp sau|8-bit|Màu nước|Ngục tối|Hư không|Áp phích pop|1960|Dither punk|Lạnh|Ấm|Rực rỡ|Noir|Xanh và cam|Nâu đỏ|Hoài cổ|Quái thú|Hủy diệt|Lưới|Ánh sáng đen|Sương sa mạc|Máu|Địa ngục|Lửa|Ba ngôi|Pusher|Ác quỷ|Vùng ma túy|Ánh trăng|Mike Klubnika',
}
ROWS['latam']=ROWS['spanish'];ROWS['portuguese']=ROWS['brazilian'];ROWS['koreana']=ROWS['korean']
# Keep the reference title recognizable in every language.
ROWS = {lang: names + '|The Walking Dead|TF2|Minecraft' for lang, names in ROWS.items()}
for runtime in (ROOT.parent/'game/left4dead3',ROOT/'runtime/left4dead3'):
 for p in (runtime/'resource').glob('l4d360ui_*.txt'):
  lang=p.stem.removeprefix('l4d360ui_').removeprefix('tu_');raw=p.read_bytes();enc='utf-16' if raw.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-8-sig';s=raw.decode(enc)
  labels=ROWS[lang].split('|');assert len(labels)==37,(lang,len(labels))
  off=re.search(r'"L4D360UI_MP_Off"\s+"([^"]*)"',s,re.I);assert off,p
  for i,value in enumerate([off[1]]+labels):
   token='L4D360UI_VisualFilter_'+str(i)
   s,count=re.subn(r'("'+token+r'"\s+)"[^"]*"',lambda m:m[1]+'"'+value+'"',s)
   if count==0 and i>=35:
    # Append the new persistent ID beside its predecessor, preserving CRLF and indentation.
    previous=rf'^([ \t]*)"L4D360UI_VisualFilter_{i-1}"[ \t]+"[^"\r\n]*"[ \t]*(\r?\n)'
    s,count=re.subn(previous,lambda m:m[0]+m[1]+'"'+token+'" "'+value+'"'+m[2],s,flags=re.M)
   assert count==1,(p,i,count)
  p.write_bytes(s.encode(enc))
print('Localized every visual filter label in 29 languages, base and TU, both runtime trees.')
