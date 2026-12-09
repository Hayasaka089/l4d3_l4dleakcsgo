"""Update gallery captions in every existing base/TU catalog, preserving encoding."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
ROWS = {
 'english': 'Select a card. Scroll down to see more filters.|Current game scene|Demo game scene|Refresh preview',
 'spanish': 'Selecciona una tarjeta. Baja para ver mas filtros.|Escena de tu partida|Escena de demostracion|Actualizar vista previa',
 'brazilian': 'Selecione um cartão. Role para ver mais filtros.|Cena da sua partida|Cena de demonstração|Atualizar prévia',
 'french': 'Sélectionnez une carte. Faites défiler pour voir les autres filtres.|Scène de votre partie|Scène de démonstration|Actualiser l’aperçu',
 'german': 'Wähle eine Kachel. Scrolle für weitere Filter.|Aktuelle Spielszene|Beispielszene|Vorschau aktualisieren',
 'italian': 'Seleziona una scheda. Scorri per vedere altri filtri.|Scena della tua partita|Scena dimostrativa|Aggiorna anteprima',
 'russian': 'Выберите карточку. Прокрутите вниз, чтобы увидеть другие фильтры.|Сцена из вашей игры|Демонстрационная сцена|Обновить предпросмотр',
 'ukrainian': 'Виберіть картку. Прокрутіть униз, щоб побачити інші фільтри.|Сцена з вашої гри|Демонстраційна сцена|Оновити попередній перегляд',
 'polish': 'Wybierz kartę. Przewiń w dół, aby zobaczyć więcej filtrów.|Scena z twojej gry|Scena demonstracyjna|Odśwież podgląd',
 'czech': 'Vyberte kartu. Posunutím dolů zobrazíte další filtry.|Scéna z vaší hry|Ukázková scéna|Obnovit náhled',
 'dutch': 'Kies een kaart. Scrol omlaag voor meer filters.|Scène uit je spel|Voorbeeldscène|Voorbeeld vernieuwen',
 'danish': 'Vælg et kort. Rul ned for at se flere filtre.|Scene fra dit spil|Demoscene|Opdater forhåndsvisning',
 'finnish': 'Valitse kortti. Vieritä alas nähdäksesi lisää suodattimia.|Nykyinen pelinäkymä|Esimerkkipelinäkymä|Päivitä esikatselu',
 'swedish': 'Välj ett kort. Rulla ned för att se fler filter.|Scen från ditt spel|Demoscen|Uppdatera förhandsvisning',
 'norwegian': 'Velg et kort. Rull ned for å se flere filtre.|Scene fra spillet ditt|Demoscene|Oppdater forhåndsvisning',
 'hungarian': 'Válassz egy kártyát. Görgess le további szűrőkért.|Jelenet a játékodból|Bemutatójelenet|Előnézet frissítése',
 'romanian': 'Selectează un card. Derulează în jos pentru mai multe filtre.|Scenă din jocul tău|Scenă demonstrativă|Actualizează previzualizarea',
 'bulgarian': 'Изберете карта. Превъртете надолу за още филтри.|Сцена от вашата игра|Демонстрационна сцена|Обнови прегледа',
 'greek': 'Επιλέξτε μια κάρτα. Κάντε κύλιση για περισσότερα φίλτρα.|Σκηνή από το παιχνίδι σας|Δοκιμαστική σκηνή|Ανανέωση προεπισκόπησης',
 'japanese': 'カードを選択してください。下にスクロールすると他のフィルターを表示します。|現在のゲーム画面|デモのゲーム画面|プレビューを更新',
 'korean': '카드를 선택하세요. 아래로 스크롤하면 더 많은 필터를 볼 수 있습니다.|현재 게임 장면|데모 게임 장면|미리 보기 새로 고침',
 'schinese': '选择卡片。向下滚动以查看更多滤镜。|当前游戏场景|演示游戏场景|刷新预览',
 'tchinese': '選擇卡片。向下捲動以查看更多濾鏡。|目前遊戲場景|示範遊戲場景|重新整理預覽',
 'thai': 'เลือกการ์ด เลื่อนลงเพื่อดูฟิลเตอร์เพิ่มเติม|ฉากจากเกมของคุณ|ฉากสาธิตเกม|รีเฟรชตัวอย่าง',
 'turkish': 'Bir kart seç. Daha fazla filtre için aşağı kaydır.|Mevcut oyun sahnesi|Örnek oyun sahnesi|Önizlemeyi yenile',
 'vietnamese': 'Chọn một thẻ. Cuộn xuống để xem thêm bộ lọc.|Cảnh trong trận của bạn|Cảnh trò chơi mẫu|Làm mới bản xem trước',
}
for alias, base in [('latam', 'spanish'), ('portuguese', 'brazilian'), ('koreana', 'korean')]:
    ROWS[alias] = ROWS[base]
CAMERAS = {
 'english': 'Caster camera', 'spanish': 'Camara de comentarista',
 'brazilian': 'Câmera de transmissão', 'french': 'Caméra de diffusion',
 'german': 'Kommentatorkamera', 'italian': 'Telecamera del commentatore',
 'russian': 'Камера комментатора', 'ukrainian': 'Камера коментатора',
 'polish': 'Kamera komentatora', 'czech': 'Kamera komentátora',
 'dutch': 'Commentatorcamera', 'danish': 'Kommentatorkamera',
 'finnish': 'Selostajakamera', 'swedish': 'Kommentatorkamera',
 'norwegian': 'Kommentatorkamera', 'hungarian': 'Közvetítői kamera',
 'romanian': 'Camera comentatorului', 'bulgarian': 'Камера на коментатора',
 'greek': 'Κάμερα σχολιαστή', 'japanese': '配信用カメラ',
 'korean': '중계 카메라', 'schinese': '解说摄像机', 'tchinese': '解說攝影機',
 'thai': 'กล้องผู้บรรยาย', 'turkish': 'Yayıncı kamerası', 'vietnamese': 'Camera bình luận viên',
}
for alias, base in [('latam', 'spanish'), ('portuguese', 'brazilian'), ('koreana', 'korean')]:
    CAMERAS[alias] = CAMERAS[base]
keys = ['Description', 'CurrentScene', 'DemoScene']
count = 0
for runtime in (ROOT.parent / 'game/left4dead3', ROOT / 'runtime/left4dead3'):
    for path in (runtime / 'resource').glob('l4d360ui_*.txt'):
        lang = path.stem.removeprefix('l4d360ui_').removeprefix('tu_')
        raw = path.read_bytes()
        enc = 'utf-16' if raw.startswith((b'\xff\xfe', b'\xfe\xff')) else 'utf-8-sig' if raw.startswith(b'\xef\xbb\xbf') else 'utf-8'
        text = raw.decode(enc)
        newline = '\r\n' if '\r\n' in text else '\n'
        captions = [('L4D360UI_Filters_' + key, value) for key, value in zip(keys, ROWS[lang].split('|'))]
        # This existing entry was untranslated outside English/Spanish; the
        # strict check of the parent window exposed the missing captions.
        if '"L4D360UI_MP_CasterCamera"' not in text:
            captions.append(('L4D360UI_MP_CasterCamera', CAMERAS[lang]))
        for token, value in captions:
            pattern = r'("' + token + r'"\s+)"[^"]*"'
            if re.search(pattern, text):
                text, matches = re.subn(pattern, lambda m: m[1] + '"' + value + '"', text)
                assert matches == 1, (path, token)
            else:
                end = text.rfind('}')
                end = text.rfind('}', 0, end)
                assert end >= 0
                text = text[:end] + '\t\t"' + token + '" "' + value + '"' + newline + text[end:]
        path.write_bytes(text.encode(enc))
        count += 1
print(f'Updated gallery captions in {count} catalogs.')
