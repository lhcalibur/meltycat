#include "tray_menu.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>

namespace {

constexpr UINT exitCommand = 1;

constexpr UINT changeSkinCommand = 25;
constexpr UINT checkForUpdatesCommand = 30;
constexpr UINT encountersCommand = 31;
constexpr UINT musicCommand = 32;
constexpr UINT musicPrivacyCommand = 33;
constexpr UINT settingsCommand = 34;
constexpr UINT firstCustomCommand = 1000;

constexpr wchar_t startupKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t startupValue[] = L"meltycat";
constexpr wchar_t preferencesKey[] = L"Software\\meltycat";
constexpr wchar_t catSizeValue[] = L"CatSizePercent";

LSTATUS StartupRegistrationStatus() {
    DWORD bytes = 0;
    return RegGetValueW(HKEY_CURRENT_USER, startupKey, startupValue, RRF_RT_ANY | RRF_NOEXPAND,
                        nullptr, nullptr, &bytes);
}

void RegisterStartup() {
    const auto executable = ExecutablePath();
    if (executable.empty()) return;
    const auto command = L"\"" + executable.native() + L"\"";
    RegSetKeyValueW(HKEY_CURRENT_USER, startupKey, startupValue, REG_SZ, command.c_str(),
                    static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
}

constexpr struct { UINT command; const char* setting; } skinChoices[]{
    {22, "ragdoll"}, {26, "ragdoll-mix"}, {23, "maine-coon"}, {24, "siberian"}, {9, "orange-tabby"},
    {2, "black"}, {21, "li-hua"}, {10, "classic-tuxedo"}, {3, "tuxedo"}
};

constexpr struct { const char* setting; PoofMode mode; } poofChoices[]{
    {"quiet", PoofMode::Quiet},
    {"always", PoofMode::Always},
    {"off", PoofMode::Off},
};

struct LanguageChoice {
    const char* setting;
    const wchar_t* name;
    const wchar_t* languageLabel;
    const wchar_t* skinLabels[std::size(skinChoices)];
    const wchar_t* exitLabel;
};

constexpr LanguageChoice languageChoices[]{
    {"zh-CN", L"简体中文", L"语言", {L"布偶猫", L"布偶混血", L"缅因猫", L"西伯利亚猫", L"橘虎斑", L"黑猫", L"狸花猫", L"奶牛猫", L"海胆（Uni）"}, L"退出 meltycat"},
    {"zh-TW", L"繁體中文", L"語言", {L"布偶貓", L"布偶混血", L"緬因貓", L"西伯利亞貓", L"橘虎斑", L"黑貓", L"狸花貓", L"奶牛貓", L"海膽（Uni）"}, L"結束 meltycat"},
    {"en", L"English", L"Language", {L"Ragdoll", L"Ragdoll Mix", L"Maine Coon", L"Siberian", L"Orange Tabby", L"Black", L"Li Hua", L"Tuxedo", L"Uni"}, L"Exit meltycat"},
    {"ja", L"日本語", L"言語", {L"ラグドール", L"ラグドールミックス", L"メインクーン", L"サイベリアン", L"茶トラ", L"黒猫", L"キジトラ", L"白黒猫", L"ウニ（Uni）"}, L"meltycat を終了"},
    {"ko", L"한국어", L"언어", {L"랙돌", L"랙돌 믹스", L"메인쿤", L"시베리안", L"치즈태비", L"검은 고양이", L"고등어태비", L"흑백 고양이", L"우니 (Uni)"}, L"meltycat 종료"},
    {"es", L"Español", L"Idioma",
     {L"Ragdoll", L"Ragdoll mestizo", L"Maine Coon", L"Siberiano", L"Gato atigrado naranja", L"Gato negro", L"Gato atigrado marrón", L"Gato blanco y negro", L"Uni"}, L"Salir de meltycat"},
    {"fr", L"Français", L"Langue",
     {L"Ragdoll", L"Ragdoll croisé", L"Maine Coon", L"Sibérien", L"Chat roux tigré", L"Chat noir", L"Chat brun tigré", L"Chat noir et blanc", L"Uni"}, L"Quitter meltycat"},
    {"ru", L"Русский язык", L"Язык",
     {L"Рэгдолл", L"Метис рэгдолла", L"Мейн-кун", L"Сибирская кошка", L"Рыжий полосатый кот", L"Чёрный кот", L"Коричневый полосатый кот", L"Чёрно-белый кот", L"Уни (Uni)"}, L"Выйти из meltycat"},
    {"th", L"ภาษาไทย", L"ภาษา", {L"แร็กดอลล์", L"แร็กดอลล์ผสม", L"เมนคูน", L"ไซบีเรียน", L"แมวส้มลายเสือ", L"แมวดำ", L"แมวลายสลิด", L"แมวขาวดำ", L"Uni"}, L"ออกจาก meltycat"},
    {"vi", L"Tiếng Việt", L"Ngôn ngữ", {L"Mèo Ragdoll", L"Mèo Ragdoll lai", L"Mèo Maine Coon", L"Mèo Siberia", L"Mèo mướp cam", L"Mèo đen", L"Mèo mướp nâu", L"Mèo đen trắng", L"Uni"}, L"Thoát meltycat"},
    {"de", L"Deutsch", L"Sprache",
     {L"Ragdoll", L"Ragdoll-Mix", L"Maine Coon", L"Sibirische Katze", L"Orange getigerte Katze", L"Schwarze Katze", L"Braun getigerte Katze", L"Schwarz-weiße Katze", L"Uni"}, L"meltycat beenden"},
    {"id", L"Bahasa Indonesia", L"Bahasa",
     {L"Ragdoll", L"Ragdoll campuran", L"Maine Coon", L"Kucing Siberia", L"Kucing jingga belang", L"Kucing hitam", L"Kucing belang cokelat", L"Kucing hitam putih", L"Uni"}, L"Keluar dari meltycat"},
    {"pt", L"Português", L"Idioma",
     {L"Ragdoll", L"Ragdoll mestiço", L"Maine Coon", L"Siberiano", L"Gato laranja tigrado", L"Gato preto", L"Gato tigrado castanho", L"Gato preto e branco", L"Uni"}, L"Sair do meltycat"},
    {"tr", L"Türkçe", L"Dil", {L"Ragdoll", L"Ragdoll melezi", L"Maine Coon", L"Sibirya kedisi", L"Turuncu tekir", L"Siyah kedi", L"Kahverengi tekir", L"Siyah beyaz kedi", L"Uni"}, L"meltycat’i kapat"},
    {"it", L"Italiano", L"Lingua",
     {L"Ragdoll", L"Ragdoll meticcio", L"Maine Coon", L"Siberiano", L"Gatto arancione tigrato", L"Gatto nero", L"Gatto soriano marrone", L"Gatto bianco e nero", L"Uni"}, L"Esci da meltycat"},
};

constexpr struct {
    const wchar_t* toggle;
    const wchar_t* supportedPlayers;
    const wchar_t* playerInaudible;
    const wchar_t* unavailable;
} musicTexts[]{
    {L"跟着音乐点头", L"支持 Spotify、网易云、QQ 音乐等",
     L"听不到音乐：检查录音权限…", L"无法采集音乐声音"},
    {L"跟著音樂點頭", L"支援 Spotify、網易雲、QQ 音樂等",
     L"聽不到音樂：檢查錄音權限…", L"無法擷取音樂聲音"},
    {L"Nod Along to Music", L"Spotify and other music apps",
     L"Can't Hear the Music: Check Permissions…", L"Music audio capture unavailable"},
    {L"音楽に合わせてうなずく", L"Spotify などの音楽アプリに対応",
     L"音楽が聞こえません：アクセス権を確認…", L"音楽の音声を取得できません"},
    {L"음악에 맞춰 고개 끄덕이기", L"Spotify 등 음악 앱 지원",
     L"음악이 들리지 않음: 권한 확인…", L"음악 오디오를 캡처할 수 없음"},
    {L"Seguir el ritmo de la música", L"Spotify y otras apps de música",
     L"No se oye la música: revisar permisos…", L"No se puede capturar el audio de la música"},
    {L"Hocher la tête en musique", L"Spotify et d’autres apps de musique",
     L"Musique inaudible : vérifier les autorisations…", L"Capture audio de la musique indisponible"},
    {L"Кивать под музыку", L"Spotify и другие музыкальные приложения",
     L"Музыку не слышно: проверить разрешения…", L"Не удаётся захватить звук музыки"},
    {L"พยักหน้าตามเพลง", L"Spotify และแอปเพลงอื่นๆ",
     L"ไม่ได้ยินเพลง: ตรวจสอบสิทธิ์…", L"ไม่สามารถจับเสียงเพลงได้"},
    {L"Gật gù theo nhạc", L"Spotify và các ứng dụng nghe nhạc khác",
     L"Không nghe được nhạc: kiểm tra quyền…", L"Không thể thu âm thanh nhạc"},
    {L"Zur Musik mitnicken", L"Spotify und andere Musik-Apps",
     L"Musik nicht hörbar: Berechtigungen prüfen …", L"Musikaudio kann nicht erfasst werden"},
    {L"Mengangguk mengikuti musik", L"Spotify dan aplikasi musik lainnya",
     L"Musik tidak terdengar: periksa izin…", L"Audio musik tidak dapat ditangkap"},
    {L"Acompanhar a música com a cabeça", L"Spotify e outros apps de música",
     L"Não se ouve a música: verificar permissões…", L"Não é possível captar o áudio da música"},
    {L"Müzikle kafa salla", L"Spotify ve diğer müzik uygulamaları",
     L"Müzik duyulmuyor: izinleri kontrol et…", L"Müzik sesi yakalanamıyor"},
    {L"Muovi la testa a ritmo di musica", L"Spotify e altre app di musica",
     L"La musica non si sente: controlla i permessi…", L"Impossibile acquisire l’audio della musica"},
};
static_assert(std::size(musicTexts) == std::size(languageChoices));

constexpr SkinText skinTexts[]{
    {L"换皮肤…", L"把皮肤文件拖到这里，或按 Ctrl+V 粘贴皮肤内容", L"选择文件…", L"粘贴",
     L"复制 AI 指南", L"已复制。把指南和猫的照片一起发给 AI，再把它生成的内容导入这里。", L"删除", L"已导入", L"无法导入",
     L"去 meltycat.app 挑更多猫和配饰",
     L"这是一件配饰。meltycat 只收整只猫：先在 meltycat.app/skins 把它戴到猫身上，再把猫带回这里。"},
    {L"換皮膚…", L"把皮膚檔案拖到這裡，或按 Ctrl+V 貼上皮膚內容", L"選擇檔案…", L"貼上",
     L"複製 AI 指南", L"已複製。把指南和貓的照片一起傳給 AI，再把它產生的內容匯入這裡。", L"刪除", L"已匯入", L"無法匯入",
     L"到 meltycat.app 挑更多貓和配飾",
     L"這是一件配飾。meltycat 只收整隻貓：先在 meltycat.app/skins 把它戴到貓身上，再把貓帶回這裡。"},
    {L"Change Skin…", L"Drop a skin file here, or press Ctrl+V to paste skin text", L"Choose File…", L"Paste",
     L"Copy AI Guide", L"Copied. Send the guide and a photo of your cat to an AI, then import what it gives you here.", L"Delete", L"Imported", L"Couldn't import",
     L"More cats and accessories at meltycat.app",
     L"This is an accessory. meltycat takes whole cats: put it on a cat at meltycat.app/skins, then bring the cat here."},
    {L"スキンを変更…", L"スキンファイルをここにドロップするか、Ctrl+V でスキンの内容を貼り付けてください", L"ファイルを選択…", L"貼り付け",
     L"AI ガイドをコピー", L"コピーしました。ガイドと猫の写真を AI に送り、生成された内容をここに読み込んでください。", L"削除", L"読み込みました", L"読み込めません",
     L"meltycat.app で猫やアクセサリーをもっと探す",
     L"これはアクセサリーです。meltycat は猫まるごとしか読み込めません。meltycat.app/skins で猫に着けてから、その猫をここに持ってきてください。"},
    {L"스킨 바꾸기…", L"스킨 파일을 여기에 끌어 놓거나 Ctrl+V로 스킨 내용을 붙여 넣으세요", L"파일 선택…", L"붙여넣기",
     L"AI 가이드 복사", L"복사했습니다. 가이드와 고양이 사진을 AI에 보내고, 만들어 준 내용을 여기로 가져오세요.", L"삭제", L"가져왔습니다", L"가져올 수 없음",
     L"meltycat.app에서 고양이와 액세서리 더 보기",
     L"액세서리 파일입니다. meltycat은 고양이 전체만 가져올 수 있어요. meltycat.app/skins에서 고양이에게 씌운 뒤 그 고양이를 여기로 가져오세요."},
    {L"Cambiar skin…", L"Suelta aquí un archivo de skin o pulsa Ctrl+V para pegar su contenido", L"Elegir archivo…", L"Pegar",
     L"Copiar guía para IA", L"Copiado. Envía la guía y una foto de tu gato a una IA e importa aquí lo que te devuelva.", L"Eliminar", L"Importado", L"No se pudo importar",
     L"Más gatos y accesorios en meltycat.app",
     L"Esto es un accesorio. meltycat solo importa gatos completos: pónselo a un gato en meltycat.app/skins y trae aquí ese gato."},
    {L"Changer de skin…", L"Déposez un fichier de skin ici, ou appuyez sur Ctrl+V pour coller son contenu", L"Choisir un fichier…", L"Coller",
     L"Copier le guide pour l’IA", L"Copié. Envoyez le guide et une photo de votre chat à une IA, puis importez ici ce qu’elle vous renvoie.", L"Supprimer", L"Importé", L"Impossible d’importer",
     L"Plus de chats et d’accessoires sur meltycat.app",
     L"Ceci est un accessoire. meltycat n’importe que des chats complets : mettez-le à un chat sur meltycat.app/skins, puis importez ce chat ici."},
    {L"Сменить скин…", L"Перетащите сюда файл скина или нажмите Ctrl+V, чтобы вставить его содержимое", L"Выбрать файл…", L"Вставить",
     L"Скопировать гайд для ИИ", L"Скопировано. Отправьте гайд и фото кошки ИИ, а затем импортируйте сюда полученный результат.", L"Удалить", L"Импортировано", L"Не удалось импортировать",
     L"Больше кошек и аксессуаров на meltycat.app",
     L"Это аксессуар. meltycat импортирует только кошку целиком: наденьте его на кошку на meltycat.app/skins и импортируйте сюда эту кошку."},
    {L"เปลี่ยนสกิน…", L"ลากไฟล์สกินมาวางที่นี่ หรือกด Ctrl+V เพื่อวางเนื้อหาสกิน", L"เลือกไฟล์…", L"วาง",
     L"คัดลอกคู่มือสำหรับ AI", L"คัดลอกแล้ว ส่งคู่มือพร้อมรูปแมวของคุณให้ AI แล้วนำสิ่งที่ได้มานำเข้าที่นี่", L"ลบ", L"นำเข้าแล้ว", L"นำเข้าไม่ได้",
     L"ดูแมวและเครื่องประดับเพิ่มเติมที่ meltycat.app",
     L"นี่คือเครื่องประดับ meltycat รับเฉพาะแมวทั้งตัว ให้ใส่ให้แมวที่ meltycat.app/skins ก่อน แล้วค่อยนำแมวตัวนั้นมาที่นี่"},
    {L"Đổi skin…", L"Kéo tệp skin vào đây hoặc nhấn Ctrl+V để dán nội dung", L"Chọn tệp…", L"Dán",
     L"Sao chép hướng dẫn cho AI", L"Đã sao chép. Gửi hướng dẫn và ảnh mèo của bạn cho AI, rồi nhập kết quả vào đây.", L"Xóa", L"Đã nhập", L"Không thể nhập",
     L"Thêm mèo và phụ kiện tại meltycat.app",
     L"Đây là một phụ kiện. meltycat chỉ nhận cả con mèo: hãy đeo nó cho mèo tại meltycat.app/skins rồi mang con mèo đó vào đây."},
    {L"Skin ändern…", L"Ziehe eine Skin-Datei hierher oder drücke Ctrl+V, um den Inhalt einzufügen", L"Datei auswählen…", L"Einfügen",
     L"KI-Anleitung kopieren", L"Kopiert. Schicke die Anleitung und ein Foto deiner Katze an eine KI und importiere das Ergebnis hier.", L"Löschen", L"Importiert", L"Import nicht möglich",
     L"Mehr Katzen und Accessoires auf meltycat.app",
     L"Das ist ein Accessoire. meltycat nimmt nur ganze Katzen: Zieh es auf meltycat.app/skins einer Katze an und importiere dann die Katze hier."},
    {L"Ganti skin…", L"Seret file skin ke sini, atau tekan Ctrl+V untuk menempelkan isinya", L"Pilih file…", L"Tempel",
     L"Salin panduan AI", L"Tersalin. Kirim panduan dan foto kucingmu ke AI, lalu impor hasilnya di sini.", L"Hapus", L"Diimpor", L"Tidak bisa mengimpor",
     L"Kucing dan aksesori lainnya di meltycat.app",
     L"Ini aksesori. meltycat hanya menerima kucing utuh: pakaikan ke kucing di meltycat.app/skins, lalu bawa kucing itu ke sini."},
    {L"Trocar skin…", L"Arraste um arquivo de skin para cá ou pressione Ctrl+V para colar o conteúdo", L"Escolher arquivo…", L"Colar",
     L"Copiar guia para IA", L"Copiado. Envie o guia e uma foto do seu gato para uma IA e importe aqui o que ela gerar.", L"Apagar", L"Importado", L"Não foi possível importar",
     L"Mais gatos e acessórios em meltycat.app",
     L"Isto é um acessório. O meltycat só importa gatos inteiros: coloque-o num gato em meltycat.app/skins e depois traga esse gato para cá."},
    {L"Skin değiştir…", L"Bir skin dosyasını buraya sürükleyin veya içeriğini yapıştırmak için Ctrl+V’ye basın", L"Dosya seç…", L"Yapıştır",
     L"Yapay zekâ rehberini kopyala", L"Kopyalandı. Rehberi ve kedinizin fotoğrafını bir yapay zekâya gönderin, sonra verdiği sonucu buraya aktarın.", L"Sil", L"İçe aktarıldı", L"İçe aktarılamadı",
     L"Daha fazla kedi ve aksesuar: meltycat.app",
     L"Bu bir aksesuar. meltycat yalnızca kedinin tamamını içe aktarır: meltycat.app/skins’te bir kediye takın, sonra o kediyi buraya getirin."},
    {L"Cambia skin…", L"Trascina qui un file skin oppure premi Ctrl+V per incollarne il contenuto", L"Scegli file…", L"Incolla",
     L"Copia guida per l’IA", L"Copiato. Invia la guida e una foto del tuo gatto a un’IA, poi importa qui ciò che ti restituisce.", L"Elimina", L"Importato", L"Impossibile importare",
     L"Altri gatti e accessori su meltycat.app",
     L"Questo è un accessorio. meltycat importa solo gatti interi: fallo indossare a un gatto su meltycat.app/skins, poi porta qui quel gatto."},
};

static_assert(std::size(skinTexts) == std::size(languageChoices));

constexpr const wchar_t* startupLabels[]{
    L"开机时启动",
    L"開機時啟動",
    L"Start with Windows",
    L"Windows の起動時に開く",
    L"Windows 시작 시 실행",
    L"Iniciar con Windows",
    L"Démarrer avec Windows",
    L"Запускать вместе с Windows",
    L"เริ่มพร้อม Windows",
    L"Khởi động cùng Windows",
    L"Mit Windows starten",
    L"Mulai bersama Windows",
    L"Iniciar com o Windows",
    L"Windows ile başlat",
    L"Avvia con Windows",
};
static_assert(std::size(startupLabels) == std::size(languageChoices));

struct PoofText {
    const wchar_t* title;
    std::array<const wchar_t*, std::size(poofChoices)> modes;
};

constexpr PoofText poofTexts[]{
    {L"出场烟雾", {L"安静一分钟后才有", L"每次都有", L"关闭"}},
    {L"出場煙霧", {L"安靜一分鐘後才有", L"每次都有", L"關閉"}},
    {L"Poof Cloud", {L"After a Quiet Minute", L"Every Time", L"Off"}},
    {L"登場の煙", {L"1分間静かになってから", L"毎回", L"オフ"}},
    {L"등장 연기", {L"1분간 조용한 뒤에만", L"매번", L"끄기"}},
    {L"Nube de aparición", {L"Tras un minuto tranquilo", L"Siempre", L"Desactivada"}},
    {L"Nuage d’apparition", {L"Après une minute calme", L"Toujours", L"Désactivé"}},
    {L"Облачко появления", {L"После минуты затишья", L"Всегда", L"Выключено"}},
    {L"ควันตอนปรากฏตัว", {L"หลังเงียบไป 1 นาที", L"ทุกครั้ง", L"ปิด"}},
    {L"Làn khói xuất hiện", {L"Sau một phút yên tĩnh", L"Mỗi lần", L"Tắt"}},
    {L"Auftrittswolke", {L"Nach einer ruhigen Minute", L"Jedes Mal", L"Aus"}},
    {L"Kepulan asap", {L"Setelah semenit tenang", L"Setiap kali", L"Mati"}},
    {L"Nuvem de entrada", {L"Após um minuto calmo", L"Sempre", L"Desligada"}},
    {L"Belirme bulutu", {L"Sakin bir dakikadan sonra", L"Her seferinde", L"Kapalı"}},
    {L"Nuvoletta d’entrata", {L"Dopo un minuto di calma", L"Ogni volta", L"Disattivata"}},
};

static_assert(std::size(poofTexts) == std::size(languageChoices));

constexpr struct { const wchar_t* menuTitle; const wchar_t* size; } settingsTexts[]{
    {L"设置…", L"大小"},
    {L"設定…", L"大小"},
    {L"Settings…", L"Size"},
    {L"設定…", L"大きさ"},
    {L"설정…", L"크기"},
    {L"Ajustes…", L"Tamaño"},
    {L"Réglages…", L"Taille"},
    {L"Настройки…", L"Размер"},
    {L"การตั้งค่า…", L"ขนาด"},
    {L"Cài đặt…", L"Kích thước"},
    {L"Einstellungen…", L"Größe"},
    {L"Pengaturan…", L"Ukuran"},
    {L"Ajustes…", L"Tamanho"},
    {L"Ayarlar…", L"Boyut"},
    {L"Impostazioni…", L"Dimensione"},
};
static_assert(std::size(settingsTexts) == std::size(languageChoices));

constexpr EncountersText encountersTexts[]{
    {L"际遇", L"启用际遇", L"螃蟹", L"小猫睡着时，螃蟹偶尔会悄悄溜过来。接上 Claude Code 或 Codex 后，你用它们干活时螃蟹也会来。",
     L"已关闭", L"已开启：小猫睡着后，螃蟹可能会来", L"小猫睡着了，螃蟹来了", L"螃蟹跟着 {tool} 来了",
     L"还没收到 Claude Code 或 Codex 的信号", L"上次收到 {tool} 的信号：{when}", L"刚刚", L"{n} 分钟前", L"复制安装指南", L"已复制"},
    {L"際遇", L"啟用際遇", L"螃蟹", L"小貓睡著時，螃蟹偶爾會悄悄溜過來。連結 Claude Code 或 Codex 後，你用它們工作時，螃蟹也會過來。",
     L"已關閉", L"已開啟：小貓睡著後，螃蟹可能會來", L"小貓睡著了，螃蟹來了", L"螃蟹跟著 {tool} 來了",
     L"還沒收到 Claude Code 或 Codex 的訊號", L"上次收到 {tool} 的訊號：{when}", L"剛剛", L"{n} 分鐘前", L"複製安裝指南", L"已複製"},
    {L"Encounters", L"Enable Encounters", L"Crab", L"A crab sometimes sneaks over while your cat sleeps. Connect Claude Code or Codex and it may also visit while you work with them.",
     L"Off", L"On: the crab may come once the cat falls asleep", L"The cat is asleep, and the crab is here", L"The crab came with {tool}",
     L"No signal from Claude Code or Codex yet", L"Last signal from {tool}: {when}", L"just now", L"{n} min ago", L"Copy Install Guide", L"Copied"},
    {L"出会い", L"出会いを有効にする", L"カニ", L"猫が眠っていると、ときどきカニがこっそりやって来ます。Claude Code や Codex と連携すると、作業中にも遊びに来ることがあります。",
     L"オフ", L"オン：猫が眠ると、カニが来るかもしれません", L"カニが来ています：猫が眠っています", L"{tool} と一緒にカニが来ました",
     L"Claude Code や Codex からの信号はまだありません", L"{tool} からの最後の信号：{when}", L"たった今", L"{n} 分前", L"インストールガイドをコピー", L"コピーしました"},
    {L"만남", L"만남 켜기", L"게", L"고양이가 자는 동안 가끔 게가 살금살금 다가와요. Claude Code나 Codex를 연결하면 작업하는 동안에도 놀러 올 수 있어요.",
     L"꺼짐", L"켜짐: 고양이가 잠들면 게가 올지도 몰라요", L"게가 왔어요: 고양이가 자고 있어요", L"{tool}와(과) 함께 게가 왔어요",
     L"아직 Claude Code나 Codex의 신호가 없습니다", L"{tool}의 마지막 신호: {when}", L"방금", L"{n}분 전", L"설치 가이드 복사", L"복사됨"},
    {L"Encuentros", L"Activar encuentros", L"Cangrejo", L"Mientras tu gato duerme, a veces se acerca un cangrejo a hurtadillas. Conecta Claude Code o Codex y también puede pasar de visita mientras trabajas con ellos.",
     L"Desactivado", L"Activado: el cangrejo puede venir cuando el gato se duerma", L"El cangrejo está aquí: el gato duerme", L"El cangrejo vino con {tool}",
     L"Aún no hay señal de Claude Code ni de Codex", L"Última señal de {tool}: {when}", L"ahora mismo", L"hace {n} min", L"Copiar guía de instalación", L"Copiada"},
    {L"Rencontres", L"Activer les rencontres", L"Crabe", L"Pendant que votre chat dort, un crabe s’approche parfois à pas de loup. Connectez Claude Code ou Codex : il viendra peut-être aussi faire un tour pendant que vous travaillez avec eux.",
     L"Désactivé", L"Activé : le crabe peut venir quand le chat s’endort", L"Le crabe est là : le chat dort", L"Le crabe est venu avec {tool}",
     L"Aucun signal de Claude Code ou de Codex pour l’instant", L"Dernier signal de {tool} : {when}", L"à l’instant", L"il y a {n} min", L"Copier le guide d’installation", L"Copié"},
    {L"Встречи", L"Включить встречи", L"Краб", L"Пока ваша кошка спит, к ней иногда тихонько подкрадывается краб. Подключите Claude Code или Codex — и он может заглянуть и тогда, когда вы с ними работаете.",
     L"Выключено", L"Включено: краб может прийти, когда кошка уснёт", L"Краб здесь: кошка спит", L"Краб пришёл вместе с {tool}",
     L"Сигналов от Claude Code или Codex пока нет", L"Последний сигнал от {tool}: {when}", L"только что", L"{n} мин назад", L"Скопировать инструкцию по установке", L"Скопировано"},
    {L"การพบปะ", L"เปิดใช้การพบปะ", L"ปู", L"ระหว่างที่แมวของคุณหลับ บางครั้งจะมีปูแอบย่องเข้ามาหา เชื่อมต่อ Claude Code หรือ Codex แล้วปูอาจแวะมาตอนที่คุณกำลังทำงานกับมันด้วย",
     L"ปิด", L"เปิด: ปูอาจมาเมื่อแมวหลับ", L"ปูมาแล้ว: แมวกำลังหลับ", L"ปูมากับ {tool}",
     L"ยังไม่ได้รับสัญญาณจาก Claude Code หรือ Codex", L"สัญญาณล่าสุดจาก {tool}: {when}", L"เมื่อสักครู่", L"{n} นาทีที่แล้ว", L"คัดลอกคู่มือการติดตั้ง", L"คัดลอกแล้ว"},
    {L"Cuộc gặp gỡ", L"Bật gặp gỡ", L"Cua", L"Khi mèo của bạn ngủ, thỉnh thoảng sẽ có một chú cua rón rén bò tới. Kết nối Claude Code hoặc Codex, cua cũng có thể ghé chơi khi bạn làm việc với chúng.",
     L"Tắt", L"Bật: cua có thể tới khi mèo ngủ", L"Cua đang ở đây: mèo đang ngủ", L"Cua tới cùng {tool}",
     L"Chưa nhận được tín hiệu từ Claude Code hoặc Codex", L"Tín hiệu gần nhất từ {tool}: {when}", L"vừa xong", L"{n} phút trước", L"Sao chép hướng dẫn cài đặt", L"Đã sao chép"},
    {L"Begegnungen", L"Begegnungen aktivieren", L"Krabbe", L"Während deine Katze schläft, schleicht sich manchmal eine Krabbe heran. Verbinde Claude Code oder Codex, dann schaut sie vielleicht auch vorbei, wenn du damit arbeitest.",
     L"Aus", L"An: Die Krabbe kann kommen, sobald die Katze schläft", L"Die Krabbe ist da: Die Katze schläft", L"Die Krabbe kam mit {tool}",
     L"Noch kein Signal von Claude Code oder Codex", L"Letztes Signal von {tool}: {when}", L"gerade eben", L"vor {n} Min.", L"Installationsanleitung kopieren", L"Kopiert"},
    {L"Pertemuan", L"Aktifkan pertemuan", L"Kepiting", L"Saat kucingmu tidur, kadang ada kepiting yang mengendap-endap mendekat. Hubungkan Claude Code atau Codex, dan kepiting itu juga bisa mampir saat kamu sedang memakainya.",
     L"Mati", L"Aktif: kepiting mungkin datang saat kucing tertidur", L"Kepiting datang: kucing sedang tidur", L"Kepiting datang bersama {tool}",
     L"Belum ada sinyal dari Claude Code atau Codex", L"Sinyal terakhir dari {tool}: {when}", L"baru saja", L"{n} menit lalu", L"Salin panduan pemasangan", L"Disalin"},
    {L"Encontros", L"Ativar encontros", L"Caranguejo", L"Enquanto seu gato dorme, às vezes um caranguejo chega de fininho. Conecte o Claude Code ou o Codex e ele também pode dar uma passada enquanto você trabalha com eles.",
     L"Desligado", L"Ligado: o caranguejo pode vir quando o gato dormir", L"O caranguejo está aqui: o gato está dormindo", L"O caranguejo veio com {tool}",
     L"Ainda nenhum sinal do Claude Code ou do Codex", L"Último sinal de {tool}: {when}", L"agora mesmo", L"há {n} min", L"Copiar guia de instalação", L"Copiado"},
    {L"Karşılaşmalar", L"Karşılaşmaları etkinleştir", L"Yengeç", L"Kediniz uyurken bazen bir yengeç usulca yanına sokulur. Claude Code veya Codex’i bağlarsanız, siz onlarla çalışırken de uğrayabilir.",
     L"Kapalı", L"Açık: kedi uyuyunca yengeç gelebilir", L"Yengeç burada: kedi uyuyor", L"Yengeç {tool} ile geldi",
     L"Henüz Claude Code veya Codex’ten sinyal yok", L"{tool} kaynağından son sinyal: {when}", L"az önce", L"{n} dk önce", L"Kurulum kılavuzunu kopyala", L"Kopyalandı"},
    {L"Incontri", L"Attiva incontri", L"Granchio", L"Mentre il tuo gatto dorme, a volte un granchio si avvicina di soppiatto. Collega Claude Code o Codex e potrebbe passare a fare un saluto anche mentre lavori con loro.",
     L"Disattivato", L"Attivo: il granchio può arrivare quando il gatto si addormenta", L"Il granchio è qui: il gatto dorme", L"Il granchio è arrivato con {tool}",
     L"Ancora nessun segnale da Claude Code o Codex", L"Ultimo segnale da {tool}: {when}", L"proprio ora", L"{n} min fa", L"Copia la guida all’installazione", L"Copiata"},
};

static_assert(std::size(encountersTexts) == std::size(languageChoices));

constexpr UpdateText updateTexts[]{
    {L"检查更新…", L"自动检查更新", L"有新版本：{new}…",
     L"meltycat {current} 已是最新版本。",
     L"meltycat {new} 已发布，你现在用的是 {current}。",
     L"无法检查更新，请稍后再试。", L"下载", L"以后再说", L"好"},
    {L"檢查更新…", L"自動檢查更新", L"有新版本：{new}…",
     L"meltycat {current} 已是最新版本。",
     L"meltycat {new} 已發布，你目前使用的是 {current}。",
     L"無法檢查更新，請稍後再試。", L"下載", L"稍後再說", L"好"},
    {L"Check for Updates…", L"Check for Updates Automatically", L"Update Available: {new}…",
     L"meltycat {current} is the latest version.",
     L"meltycat {new} is available. You have {current}.",
     L"Couldn't check for updates. Please try again later.", L"Download", L"Later", L"OK"},
    {L"アップデートを確認…", L"アップデートを自動的に確認", L"新しいバージョン {new} があります…",
     L"meltycat {current} は最新バージョンです。",
     L"meltycat {new} が公開されています。現在のバージョンは {current} です。",
     L"アップデートを確認できませんでした。しばらくしてからもう一度お試しください。", L"ダウンロード", L"後で", L"OK"},
    {L"업데이트 확인…", L"자동으로 업데이트 확인", L"새 버전 {new} 사용 가능…",
     L"meltycat {current}은(는) 최신 버전입니다.",
     L"meltycat {new}이(가) 나왔습니다. 현재 버전은 {current}입니다.",
     L"업데이트를 확인할 수 없습니다. 나중에 다시 시도하세요.", L"다운로드", L"나중에", L"확인"},
    {L"Buscar actualizaciones…", L"Buscar actualizaciones automáticamente", L"Actualización disponible: {new}…",
     L"meltycat {current} es la versión más reciente.",
     L"meltycat {new} ya está disponible. Tienes la {current}.",
     L"No se pudo buscar actualizaciones. Inténtalo más tarde.", L"Descargar", L"Más tarde", L"Aceptar"},
    {L"Rechercher les mises à jour…", L"Rechercher automatiquement les mises à jour", L"Mise à jour disponible : {new}…",
     L"meltycat {current} est la dernière version.",
     L"meltycat {new} est disponible. Vous avez la {current}.",
     L"Impossible de rechercher les mises à jour. Réessayez plus tard.", L"Télécharger", L"Plus tard", L"OK"},
    {L"Проверить обновления…", L"Проверять обновления автоматически", L"Доступно обновление: {new}…",
     L"meltycat {current} — последняя версия.",
     L"Вышла meltycat {new}. У вас {current}.",
     L"Не удалось проверить обновления. Попробуйте позже.", L"Скачать", L"Позже", L"OK"},
    {L"ตรวจหาอัปเดต…", L"ตรวจหาอัปเดตอัตโนมัติ", L"มีเวอร์ชันใหม่: {new}…",
     L"meltycat {current} เป็นเวอร์ชันล่าสุดแล้ว",
     L"meltycat {new} พร้อมให้ดาวน์โหลดแล้ว คุณใช้เวอร์ชัน {current} อยู่",
     L"ตรวจหาอัปเดตไม่ได้ โปรดลองอีกครั้งภายหลัง", L"ดาวน์โหลด", L"ไว้ทีหลัง", L"ตกลง"},
    {L"Kiểm tra cập nhật…", L"Tự động kiểm tra cập nhật", L"Có bản cập nhật: {new}…",
     L"meltycat {current} là phiên bản mới nhất.",
     L"Đã có meltycat {new}. Bạn đang dùng {current}.",
     L"Không thể kiểm tra cập nhật. Vui lòng thử lại sau.", L"Tải về", L"Để sau", L"OK"},
    {L"Nach Updates suchen…", L"Automatisch nach Updates suchen", L"Update verfügbar: {new}…",
     L"meltycat {current} ist die neueste Version.",
     L"meltycat {new} ist verfügbar. Du hast {current}.",
     L"Konnte nicht nach Updates suchen. Bitte versuche es später erneut.", L"Laden", L"Später", L"OK"},
    {L"Periksa Pembaruan…", L"Periksa Pembaruan Secara Otomatis", L"Pembaruan tersedia: {new}…",
     L"meltycat {current} adalah versi terbaru.",
     L"meltycat {new} sudah tersedia. Versi Anda {current}.",
     L"Tidak dapat memeriksa pembaruan. Coba lagi nanti.", L"Unduh", L"Nanti", L"OK"},
    {L"Procurar atualizações…", L"Procurar atualizações automaticamente", L"Atualização disponível: {new}…",
     L"meltycat {current} é a versão mais recente.",
     L"meltycat {new} já está disponível. Você tem a {current}.",
     L"Não foi possível procurar atualizações. Tente novamente mais tarde.", L"Baixar", L"Mais tarde", L"OK"},
    {L"Güncellemeleri Denetle…", L"Güncellemeleri Otomatik Denetle", L"Güncelleme var: {new}…",
     L"meltycat {current} en son sürüm.",
     L"meltycat {new} çıktı. Sizdeki sürüm {current}.",
     L"Güncellemeler denetlenemedi. Lütfen daha sonra tekrar deneyin.", L"İndir", L"Sonra", L"Tamam"},
    {L"Controlla aggiornamenti…", L"Controlla aggiornamenti automaticamente", L"Aggiornamento disponibile: {new}…",
     L"meltycat {current} è la versione più recente.",
     L"meltycat {new} è disponibile. Hai la {current}.",
     L"Impossibile controllare gli aggiornamenti. Riprova più tardi.", L"Scarica", L"Più tardi", L"OK"},
};

static_assert(std::size(updateTexts) == std::size(languageChoices));

void ReplacePlaceholder(std::wstring& text, std::wstring_view placeholder, std::wstring_view value) {
    const auto position = text.find(placeholder);
    if (position != std::wstring::npos) text.replace(position, placeholder.size(), value);
}

std::string ReadSetting(const std::filesystem::path& path) {
    std::ifstream config(path);
    std::string setting;
    config >> setting;
    return setting;
}

constexpr std::optional<std::size_t> LanguageIndex(std::string_view setting) {
    for (std::size_t i = 0; i < std::size(languageChoices); ++i) {
        if (setting == languageChoices[i].setting) return i;
    }
    return std::nullopt;
}

constexpr auto englishLanguage = *LanguageIndex("en");
constexpr auto simplifiedChinese = *LanguageIndex("zh-CN");
constexpr auto traditionalChinese = *LanguageIndex("zh-TW");
constexpr auto japaneseLanguage = *LanguageIndex("ja");

std::size_t PreferredLanguage(const wchar_t* languages) {
    for (const wchar_t* tag = languages; *tag; tag += std::char_traits<wchar_t>::length(tag) + 1) {
        std::wstring identifier(tag);
        std::transform(identifier.begin(), identifier.end(), identifier.begin(), [](wchar_t ch) -> wchar_t {
            return (ch >= L'A' && ch <= L'Z') ? static_cast<wchar_t>(ch + (L'a' - L'A')) : ch;
        });
        std::wstring_view parts(identifier);
        const auto code = parts.substr(0, parts.find(L'-'));
        if (code == L"zh") {
            auto separator = parts.find(L'-');
            while (separator != std::wstring_view::npos) {
                parts.remove_prefix(separator + 1);
                separator = parts.find(L'-');
                const auto part = parts.substr(0, separator);
                if (part == L"hant" || part == L"tw" || part == L"hk" || part == L"mo") {
                    return traditionalChinese;
                }
            }
            return simplifiedChinese;
        }
        std::string setting;
        for (const auto ch : code) {
            if (ch < L'a' || ch > L'z') break;
            setting.push_back(static_cast<char>(ch));
        }
        if (setting.size() == code.size()) {
            if (const auto index = LanguageIndex(setting)) return *index;
        }
    }
    return englishLanguage;
}

std::size_t LoadLanguage(const std::filesystem::path& path) {
    if (const auto index = LanguageIndex(ReadSetting(path))) return *index;
    ULONG count = 0, size = 0;
    if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size) || size == 0) {
        return englishLanguage;
    }
    std::wstring languages(size, L'\0');
    if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, languages.data(), &size)) {
        return englishLanguage;
    }
    return PreferredLanguage(languages.c_str());
}

bool SaveSetting(const std::filesystem::path& path, std::string_view setting) {
    if (path.empty()) return false;
    auto temporary = path;
    temporary += L".tmp";
    std::ofstream config(temporary, std::ios::binary | std::ios::trunc);
    if (!config) return false;
    config << setting << '\n';
    config.close();
    if (!config || !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(temporary.c_str());
        return false;
    }
    return true;
}

} // namespace

std::wstring UpdateText::Available(std::wstring_view version) const {
    std::wstring result(availableFormat);
    ReplacePlaceholder(result, L"{new}", version);
    return result;
}

std::wstring UpdateText::UpToDate(std::wstring_view current) const {
    std::wstring result(upToDateFormat);
    ReplacePlaceholder(result, L"{current}", current);
    return result;
}

std::wstring UpdateText::Newer(std::wstring_view version, std::wstring_view current) const {
    std::wstring result(newerFormat);
    ReplacePlaceholder(result, L"{current}", current);
    ReplacePlaceholder(result, L"{new}", version);
    return result;
}

TrayMenu::TrayMenu(const SkinLibrary& library) : library_(library) {
    const auto executable = ExecutablePath();
    if (!executable.empty()) {
        const auto directory = executable.parent_path();
        skinSettings_ = directory / L"meltycat-skin.txt";
        languageSettings_ = directory / L"meltycat-language.txt";
        poofSettings_ = directory / L"meltycat-poof.txt";
        encountersSettings_ = directory / L"meltycat-encounters.txt";
        musicSettings_ = directory / L"meltycat-music.txt";
        autoUpdateSettings_ = directory / L"meltycat-update-check.txt";
        lastUpdateSettings_ = directory / L"meltycat-last-update-check.txt";
    }
    skinId_ = ReadSetting(skinSettings_);
    skin_ = library_.Find(skinId_);
    if (!skin_) {
        skinId_ = "black";
        skin_ = library_.Find(skinId_);
    }
    languageIndex_ = LoadLanguage(languageSettings_);
    DWORD percent = 0, bytes = sizeof(percent);
    const auto status = RegGetValueW(HKEY_CURRENT_USER, preferencesKey, catSizeValue,
                                     RRF_RT_REG_DWORD, nullptr, &percent, &bytes);
    catSize_ = savedCatSize_ = cat_size::Stored(status == ERROR_SUCCESS ? std::optional{percent} : std::nullopt);
    const auto poofSetting = ReadSetting(poofSettings_);
    for (const auto& choice : poofChoices) {
        if (poofSetting == choice.setting) {
            poofMode_ = choice.mode;
            break;
        }
    }
    encountersEnabled_ = ReadSetting(encountersSettings_) == "on";
    musicEnabled_ = music::Supported() && ReadSetting(musicSettings_) == "on";
    autoCheckUpdates_ = ReadSetting(autoUpdateSettings_) != "off";
    const auto lastCheck = ReadSetting(lastUpdateSettings_);
    std::chrono::seconds::rep seconds = 0;
    const auto result = std::from_chars(lastCheck.data(), lastCheck.data() + lastCheck.size(), seconds);
    if (result.ec == std::errc{} && result.ptr == lastCheck.data() + lastCheck.size() && seconds >= 0) {
        lastUpdateCheck_ = std::chrono::seconds(seconds);
    }
}

const SkinText& TrayMenu::Text() const { return skinTexts[languageIndex_]; }
const UpdateText& TrayMenu::UpdateLabels() const { return updateTexts[languageIndex_]; }
const EncountersText& TrayMenu::EncountersLabels() const { return encountersTexts[languageIndex_]; }

SettingsText TrayMenu::SettingsLabels() const {
    const auto& text = settingsTexts[languageIndex_];
    const auto& poof = poofTexts[languageIndex_];
    const bool fullWidth = languageIndex_ == simplifiedChinese || languageIndex_ == traditionalChinese ||
                           languageIndex_ == japaneseLanguage;
    return {text.menuTitle, text.size, languageChoices[languageIndex_].languageLabel, poof.title,
            poof.modes, startupLabels[languageIndex_],
            UpdateLabels().automatically, fullWidth ? L"：" : L":"};
}

bool TrayMenu::SetEncountersEnabled(bool enabled) {
    if (encountersEnabled_ == enabled) return true;
    if (!SaveSetting(encountersSettings_, enabled ? "on" : "off")) return false;
    encountersEnabled_ = enabled;
    return true;
}

std::wstring TrayMenu::Language() const {
    const std::string_view code = languageChoices[languageIndex_].setting;
    return {code.begin(), code.end()};
}

std::size_t TrayMenu::LanguageCount() { return std::size(languageChoices); }

const wchar_t* TrayMenu::LanguageName(std::size_t index) { return languageChoices[index].name; }

bool TrayMenu::SetLanguage(std::size_t index) {
    if (index >= LanguageCount() || languageIndex_ == index) return false;
    languageIndex_ = index;
    SaveSetting(languageSettings_, languageChoices[index].setting);
    return true;
}

std::size_t TrayMenu::SelectedPoofMode() const {
    const auto found = std::find_if(std::begin(poofChoices), std::end(poofChoices),
                                    [this](const auto& choice) { return choice.mode == poofMode_; });
    return static_cast<std::size_t>(found - std::begin(poofChoices));
}

void TrayMenu::SetPoofMode(std::size_t index) {
    if (index >= std::size(poofChoices) || poofMode_ == poofChoices[index].mode) return;
    poofMode_ = poofChoices[index].mode;
    SaveSetting(poofSettings_, poofChoices[index].setting);
}

bool TrayMenu::PreviewCatSize(int sliderPosition) {
    const int percent = cat_size::Snap(sliderPosition);
    if (catSize_ == percent) return false;
    catSize_ = percent;
    return true;
}

void TrayMenu::SaveCatSize() {
    if (catSize_ == savedCatSize_) return;
    const DWORD percent = static_cast<DWORD>(catSize_);
    if (RegSetKeyValueW(HKEY_CURRENT_USER, preferencesKey, catSizeValue, REG_DWORD,
                        &percent, sizeof(percent)) == ERROR_SUCCESS) {
        savedCatSize_ = catSize_;
    }
}

bool TrayMenu::StartsWithWindows() const { return StartupRegistrationStatus() == ERROR_SUCCESS; }

void TrayMenu::SetStartsWithWindows(bool enabled) const {
    const auto status = StartupRegistrationStatus();
    if (enabled && (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND)) RegisterStartup();
    if (!enabled && status == ERROR_SUCCESS) RegDeleteKeyValueW(HKEY_CURRENT_USER, startupKey, startupValue);
}

void TrayMenu::RefreshStartupRegistration() const {
    if (StartupRegistrationStatus() == ERROR_SUCCESS) RegisterStartup();
}

void TrayMenu::SetAutoCheckUpdates(bool enabled) {
    autoCheckUpdates_ = enabled;
    SaveSetting(autoUpdateSettings_, enabled ? "on" : "off");
}

void TrayMenu::RecordUpdateCheck(std::chrono::seconds time) {
    lastUpdateCheck_ = time;
    SaveSetting(lastUpdateSettings_, std::to_string(time.count()));
}

bool TrayMenu::SetSkin(std::string_view id) {
    if (id == skinId_) return false;
    const auto selected = library_.Find(id);
    if (!selected) return false;
    skinId_ = id;
    skin_ = selected;
    SaveSetting(skinSettings_, skinId_);
    return true;
}

HMENU TrayMenu::Create(std::wstring_view availableUpdate, music::CaptureStatus musicStatus) const {
    const HMENU menu = CreatePopupMenu();
    if (!menu) return nullptr;
    const auto& language = languageChoices[languageIndex_];
    bool wasLonghair = true;
    for (std::size_t i = 0; i < std::size(skinChoices); ++i) {
        const auto& choice = skinChoices[i];
        const bool longhair = library_.Find(choice.setting)->longhair;
        if (i > 0 && wasLonghair != longhair) AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        wasLonghair = longhair;
        const UINT flags = MF_STRING | (skinId_ == choice.setting ? MF_CHECKED : MF_UNCHECKED);
        AppendMenuW(menu, flags, choice.command, language.skinLabels[i]);
    }
    const auto& custom = library_.CustomSkins();
    if (!custom.empty()) AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    for (std::size_t i = 0; i < custom.size(); ++i) {
        const auto& choice = custom[i];
        const UINT flags = MF_STRING | (skinId_ == choice.id ? MF_CHECKED : MF_UNCHECKED);
        std::wstring label = choice.skin->name;
        for (std::size_t pos = label.find(L'&'); pos != std::wstring::npos; pos = label.find(L'&', pos + 2)) {
            label.insert(pos, 1, L'&');
        }
        AppendMenuW(menu, flags, firstCustomCommand + static_cast<UINT>(i), label.c_str());
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, changeSkinCommand, Text().title);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    const std::wstring encountersTitle = std::wstring(EncountersLabels().title) + L"…";
    AppendMenuW(menu, MF_STRING, encountersCommand, encountersTitle.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    const auto& text = musicTexts[languageIndex_];
    if (music::Supported()) {
        AppendMenuW(menu, MF_STRING | (musicEnabled_ ? MF_CHECKED : MF_UNCHECKED), musicCommand, text.toggle);
        if (musicEnabled_) {
            if (musicStatus == music::CaptureStatus::PlayerInaudible) {
                AppendMenuW(menu, MF_STRING, musicPrivacyCommand, text.playerInaudible);
            } else {
                const auto* note = musicStatus == music::CaptureStatus::Unavailable ? text.unavailable : text.supportedPlayers;
                AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, note);
            }
        }
    } else {
        AppendMenuW(menu, MF_STRING | MF_GRAYED, musicCommand, text.toggle);
        AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, text.unavailable);
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, settingsCommand, settingsTexts[languageIndex_].menuTitle);
    const auto& update = UpdateLabels();
    const std::wstring updateTitle = availableUpdate.empty() ? update.checkNow : update.Available(availableUpdate);
    AppendMenuW(menu, MF_STRING, checkForUpdatesCommand, updateTitle.c_str());
    AppendMenuW(menu, MF_STRING, exitCommand, language.exitLabel);
    return menu;
}

TrayMenu::Action TrayMenu::Select(UINT command) {
    if (command == exitCommand) return Action::Exit;
    if (command == changeSkinCommand) return Action::ChangeSkin;
    if (command == checkForUpdatesCommand) return Action::CheckForUpdates;
    if (command == encountersCommand) return Action::OpenEncounters;
    if (command == settingsCommand) return Action::OpenSettings;
    if (command == musicPrivacyCommand && musicEnabled_ && music::Supported()) return Action::OpenMusicPrivacy;
    if (command == musicCommand && music::Supported()) {
        if (SaveSetting(musicSettings_, musicEnabled_ ? "off" : "on")) musicEnabled_ = !musicEnabled_;
        return Action::None;
    }

    for (const auto& choice : skinChoices) {
        if (choice.command == command && SetSkin(choice.setting)) return Action::SkinChanged;
    }
    const auto& custom = library_.CustomSkins();
    if (command >= firstCustomCommand && command - firstCustomCommand < custom.size() &&
        SetSkin(custom[command - firstCustomCommand].id)) return Action::SkinChanged;
    return Action::None;
}
