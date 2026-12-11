import Foundation

// Strings copied verbatim from tray_menu.cpp; skin names follow Skin.menuOrder.
struct Language: Equatable {
    var setting: String
    var name: String
    var menuLabel: String
    var skinNames: [String]
    var quit: String

    init?(setting: String) {
        guard let language = Language.all.first(where: { $0.setting == setting }) else { return nil }
        self = language
    }

    private init(_ setting: String, _ name: String, _ menuLabel: String, _ skinNames: [String], _ quit: String) {
        self.setting = setting
        self.name = name
        self.menuLabel = menuLabel
        self.skinNames = skinNames
        self.quit = quit
    }

    // First supported entry of the system's preferred languages, e.g. "zh-Hant-HK" or "pt-BR".
    static func system(preferred: [String] = Locale.preferredLanguages) -> Language {
        for identifier in preferred {
            let parts = identifier.split(separator: "-").map(String.init)
            guard let code = parts.first else { continue }
            let setting: String
            if code == "zh" {
                let traditional = parts.contains("Hant") || parts.contains("TW") || parts.contains("HK") || parts.contains("MO")
                setting = traditional ? "zh-TW" : "zh-CN"
            } else {
                setting = code
            }
            if let language = Language(setting: setting) { return language }
        }
        return Language(setting: "en")!
    }

    static let all: [Language] = [
        Language("zh-CN", "简体中文", "语言",
                 ["布偶猫", "布偶混血", "缅因猫", "西伯利亚猫", "橘虎斑", "黑猫", "狸花猫", "奶牛猫", "海胆（Uni）", "折耳猫"],
                 "退出 meltycat"),
        Language("zh-TW", "繁體中文", "語言",
                 ["布偶貓", "布偶混血", "緬因貓", "西伯利亞貓", "橘虎斑", "黑貓", "狸花貓", "奶牛貓", "海膽（Uni）", "摺耳貓"],
                 "結束 meltycat"),
        Language("en", "English", "Language",
                 ["Ragdoll", "Ragdoll Mix", "Maine Coon", "Siberian", "Orange Tabby", "Black", "Li Hua", "Tuxedo", "Uni", "Scottish Fold"],
                 "Exit meltycat"),
        Language("ja", "日本語", "言語",
                 ["ラグドール", "ラグドールミックス", "メインクーン", "サイベリアン", "茶トラ", "黒猫", "キジトラ", "白黒猫", "ウニ（Uni）", "スコティッシュフォールド"],
                 "meltycat を終了"),
        Language("ko", "한국어", "언어",
                 ["랙돌", "랙돌 믹스", "메인쿤", "시베리안", "치즈태비", "검은 고양이", "고등어태비", "흑백 고양이", "우니 (Uni)", "스코티시 폴드"],
                 "meltycat 종료"),
        Language("es", "Español", "Idioma",
                 ["Ragdoll", "Ragdoll mestizo", "Maine Coon", "Siberiano", "Gato atigrado naranja", "Gato negro", "Gato atigrado marrón", "Gato blanco y negro", "Uni", "Fold escocés"],
                 "Salir de meltycat"),
        Language("fr", "Français", "Langue",
                 ["Ragdoll", "Ragdoll croisé", "Maine Coon", "Sibérien", "Chat roux tigré", "Chat noir", "Chat brun tigré", "Chat noir et blanc", "Uni", "Scottish Fold"],
                 "Quitter meltycat"),
        Language("ru", "Русский язык", "Язык",
                 ["Рэгдолл", "Метис рэгдолла", "Мейн-кун", "Сибирская кошка", "Рыжий полосатый кот", "Чёрный кот", "Коричневый полосатый кот", "Чёрно-белый кот", "Уни (Uni)", "Шотландская вислоухая"],
                 "Выйти из meltycat"),
        Language("th", "ภาษาไทย", "ภาษา",
                 ["แร็กดอลล์", "แร็กดอลล์ผสม", "เมนคูน", "ไซบีเรียน", "แมวส้มลายเสือ", "แมวดำ", "แมวลายสลิด", "แมวขาวดำ", "Uni", "สก็อตติชโฟลด์"],
                 "ออกจาก meltycat"),
        Language("vi", "Tiếng Việt", "Ngôn ngữ",
                 ["Mèo Ragdoll", "Mèo Ragdoll lai", "Mèo Maine Coon", "Mèo Siberia", "Mèo mướp cam", "Mèo đen", "Mèo mướp nâu", "Mèo đen trắng", "Uni", "Mèo tai cụp Scotland"],
                 "Thoát meltycat"),
        Language("de", "Deutsch", "Sprache",
                 ["Ragdoll", "Ragdoll-Mix", "Maine Coon", "Sibirische Katze", "Orange getigerte Katze", "Schwarze Katze", "Braun getigerte Katze", "Schwarz-weiße Katze", "Uni", "Schottische Faltohrkatze"],
                 "meltycat beenden"),
        Language("id", "Bahasa Indonesia", "Bahasa",
                 ["Ragdoll", "Ragdoll campuran", "Maine Coon", "Kucing Siberia", "Kucing jingga belang", "Kucing hitam", "Kucing belang cokelat", "Kucing hitam putih", "Uni", "Scottish Fold"],
                 "Keluar dari meltycat"),
        Language("pt", "Português", "Idioma",
                 ["Ragdoll", "Ragdoll mestiço", "Maine Coon", "Siberiano", "Gato laranja tigrado", "Gato preto", "Gato tigrado castanho", "Gato preto e branco", "Uni", "Scottish Fold"],
                 "Sair do meltycat"),
        Language("tr", "Türkçe", "Dil",
                 ["Ragdoll", "Ragdoll melezi", "Maine Coon", "Sibirya kedisi", "Turuncu tekir", "Siyah kedi", "Kahverengi tekir", "Siyah beyaz kedi", "Uni", "Scottish Fold"],
                 "meltycat’i kapat"),
        Language("it", "Italiano", "Lingua",
                 ["Ragdoll", "Ragdoll meticcio", "Maine Coon", "Siberiano", "Gatto arancione tigrato", "Gatto nero", "Gatto soriano marrone", "Gatto bianco e nero", "Uni", "Scottish Fold"],
                 "Esci da meltycat"),
    ]
}

// Strings for the skin window and the custom skins in the menu.
struct SkinText {
    var changeSkin: String
    var dropHint: String
    var chooseFile: String
    var paste: String
    var copyGuide: String
    var guideCopied: String
    var delete: String
    var imported: String
    var importFailed: String
    var custom: String
    var skinsPage: String
    var accessoryFile: String
}

extension Language {
    var skinText: SkinText { Self.skinTexts[setting] ?? Self.skinTexts["en"]! }
    var colon: String { ["zh-CN", "zh-TW", "ja"].contains(setting) ? "：" : ": " }
    // The site is in English and Simplified Chinese.
    var skinsPageURL: URL { URL(string: setting.hasPrefix("zh") ? "https://meltycat.app/zh/skins/" : "https://meltycat.app/skins/")! }

    private static let skinTexts: [String: SkinText] = [
        "zh-CN": SkinText(changeSkin: "换皮肤…", dropHint: "把皮肤文件拖到这里，或按 ⌘V 粘贴皮肤内容", chooseFile: "选择文件…",
                          paste: "粘贴", copyGuide: "复制 AI 指南",
                          guideCopied: "已复制。把指南和猫的照片一起发给 AI，再把它生成的内容导入这里。",
                          delete: "删除", imported: "已导入", importFailed: "无法导入", custom: "自定义",
                          skinsPage: "去 meltycat.app 挑更多猫和配饰", accessoryFile: "这是一件配饰。meltycat 只收整只猫：先在 meltycat.app/skins 把它戴到猫身上，再把猫带回这里。"),
        "zh-TW": SkinText(changeSkin: "換皮膚…", dropHint: "把皮膚檔案拖到這裡，或按 ⌘V 貼上皮膚內容", chooseFile: "選擇檔案…",
                          paste: "貼上", copyGuide: "複製 AI 指南",
                          guideCopied: "已複製。把指南和貓的照片一起傳給 AI，再把它產生的內容匯入這裡。",
                          delete: "刪除", imported: "已匯入", importFailed: "無法匯入", custom: "自訂",
                          skinsPage: "到 meltycat.app 挑更多貓和配飾", accessoryFile: "這是一件配飾。meltycat 只收整隻貓：先在 meltycat.app/skins 把它戴到貓身上，再把貓帶回這裡。"),
        "en": SkinText(changeSkin: "Change Skin…", dropHint: "Drop a skin file here, or press ⌘V to paste skin text",
                       chooseFile: "Choose File…", paste: "Paste", copyGuide: "Copy AI Guide",
                       guideCopied: "Copied. Send the guide and a photo of your cat to an AI, then import what it gives you here.",
                       delete: "Delete", imported: "Imported", importFailed: "Couldn't import", custom: "Custom",
                       skinsPage: "More cats and accessories at meltycat.app", accessoryFile: "This is an accessory. meltycat takes whole cats: put it on a cat at meltycat.app/skins, then bring the cat here."),
        "ja": SkinText(changeSkin: "スキンを変更…", dropHint: "スキンファイルをここにドロップするか、⌘V でスキンの内容を貼り付けてください",
                       chooseFile: "ファイルを選択…", paste: "貼り付け", copyGuide: "AI ガイドをコピー",
                       guideCopied: "コピーしました。ガイドと猫の写真を AI に送り、生成された内容をここに読み込んでください。",
                       delete: "削除", imported: "読み込みました", importFailed: "読み込めません", custom: "カスタム",
                       skinsPage: "meltycat.app で猫やアクセサリーをもっと探す", accessoryFile: "これはアクセサリーです。meltycat は猫まるごとしか読み込めません。meltycat.app/skins で猫に着けてから、その猫をここに持ってきてください。"),
        "ko": SkinText(changeSkin: "스킨 바꾸기…", dropHint: "스킨 파일을 여기에 끌어 놓거나 ⌘V로 스킨 내용을 붙여 넣으세요",
                       chooseFile: "파일 선택…", paste: "붙여넣기", copyGuide: "AI 가이드 복사",
                       guideCopied: "복사했습니다. 가이드와 고양이 사진을 AI에 보내고, 만들어 준 내용을 여기로 가져오세요.",
                       delete: "삭제", imported: "가져왔습니다", importFailed: "가져올 수 없음", custom: "사용자 지정",
                       skinsPage: "meltycat.app에서 고양이와 액세서리 더 보기", accessoryFile: "액세서리 파일입니다. meltycat은 고양이 전체만 가져올 수 있어요. meltycat.app/skins에서 고양이에게 씌운 뒤 그 고양이를 여기로 가져오세요."),
        "es": SkinText(changeSkin: "Cambiar skin…", dropHint: "Suelta aquí un archivo de skin o pulsa ⌘V para pegar su contenido",
                       chooseFile: "Elegir archivo…", paste: "Pegar", copyGuide: "Copiar guía para IA",
                       guideCopied: "Copiado. Envía la guía y una foto de tu gato a una IA e importa aquí lo que te devuelva.",
                       delete: "Eliminar", imported: "Importado", importFailed: "No se pudo importar", custom: "Personalizados",
                       skinsPage: "Más gatos y accesorios en meltycat.app", accessoryFile: "Esto es un accesorio. meltycat solo importa gatos completos: pónselo a un gato en meltycat.app/skins y trae aquí ese gato."),
        "fr": SkinText(changeSkin: "Changer de skin…", dropHint: "Déposez un fichier de skin ici, ou appuyez sur ⌘V pour coller son contenu",
                       chooseFile: "Choisir un fichier…", paste: "Coller", copyGuide: "Copier le guide pour l’IA",
                       guideCopied: "Copié. Envoyez le guide et une photo de votre chat à une IA, puis importez ici ce qu’elle vous renvoie.",
                       delete: "Supprimer", imported: "Importé", importFailed: "Impossible d’importer", custom: "Personnalisés",
                       skinsPage: "Plus de chats et d’accessoires sur meltycat.app", accessoryFile: "Ceci est un accessoire. meltycat n’importe que des chats complets : mettez-le à un chat sur meltycat.app/skins, puis importez ce chat ici."),
        "ru": SkinText(changeSkin: "Сменить скин…", dropHint: "Перетащите сюда файл скина или нажмите ⌘V, чтобы вставить его содержимое",
                       chooseFile: "Выбрать файл…", paste: "Вставить", copyGuide: "Скопировать гайд для ИИ",
                       guideCopied: "Скопировано. Отправьте гайд и фото кошки ИИ, а затем импортируйте сюда полученный результат.",
                       delete: "Удалить", imported: "Импортировано", importFailed: "Не удалось импортировать", custom: "Свои",
                       skinsPage: "Больше кошек и аксессуаров на meltycat.app", accessoryFile: "Это аксессуар. meltycat импортирует только кошку целиком: наденьте его на кошку на meltycat.app/skins и импортируйте сюда эту кошку."),
        "th": SkinText(changeSkin: "เปลี่ยนสกิน…", dropHint: "ลากไฟล์สกินมาวางที่นี่ หรือกด ⌘V เพื่อวางเนื้อหาสกิน",
                       chooseFile: "เลือกไฟล์…", paste: "วาง", copyGuide: "คัดลอกคู่มือสำหรับ AI",
                       guideCopied: "คัดลอกแล้ว ส่งคู่มือพร้อมรูปแมวของคุณให้ AI แล้วนำสิ่งที่ได้มานำเข้าที่นี่",
                       delete: "ลบ", imported: "นำเข้าแล้ว", importFailed: "นำเข้าไม่ได้", custom: "กำหนดเอง",
                       skinsPage: "ดูแมวและเครื่องประดับเพิ่มเติมที่ meltycat.app", accessoryFile: "นี่คือเครื่องประดับ meltycat รับเฉพาะแมวทั้งตัว ให้ใส่ให้แมวที่ meltycat.app/skins ก่อน แล้วค่อยนำแมวตัวนั้นมาที่นี่"),
        "vi": SkinText(changeSkin: "Đổi skin…", dropHint: "Kéo tệp skin vào đây hoặc nhấn ⌘V để dán nội dung",
                       chooseFile: "Chọn tệp…", paste: "Dán", copyGuide: "Sao chép hướng dẫn cho AI",
                       guideCopied: "Đã sao chép. Gửi hướng dẫn và ảnh mèo của bạn cho AI, rồi nhập kết quả vào đây.",
                       delete: "Xóa", imported: "Đã nhập", importFailed: "Không thể nhập", custom: "Tùy chỉnh",
                       skinsPage: "Thêm mèo và phụ kiện tại meltycat.app", accessoryFile: "Đây là một phụ kiện. meltycat chỉ nhận cả con mèo: hãy đeo nó cho mèo tại meltycat.app/skins rồi mang con mèo đó vào đây."),
        "de": SkinText(changeSkin: "Skin ändern…", dropHint: "Ziehe eine Skin-Datei hierher oder drücke ⌘V, um den Inhalt einzufügen",
                       chooseFile: "Datei auswählen…", paste: "Einfügen", copyGuide: "KI-Anleitung kopieren",
                       guideCopied: "Kopiert. Schicke die Anleitung und ein Foto deiner Katze an eine KI und importiere das Ergebnis hier.",
                       delete: "Löschen", imported: "Importiert", importFailed: "Import nicht möglich", custom: "Eigene",
                       skinsPage: "Mehr Katzen und Accessoires auf meltycat.app", accessoryFile: "Das ist ein Accessoire. meltycat nimmt nur ganze Katzen: Zieh es auf meltycat.app/skins einer Katze an und importiere dann die Katze hier."),
        "id": SkinText(changeSkin: "Ganti skin…", dropHint: "Seret file skin ke sini, atau tekan ⌘V untuk menempelkan isinya",
                       chooseFile: "Pilih file…", paste: "Tempel", copyGuide: "Salin panduan AI",
                       guideCopied: "Tersalin. Kirim panduan dan foto kucingmu ke AI, lalu impor hasilnya di sini.",
                       delete: "Hapus", imported: "Diimpor", importFailed: "Tidak bisa mengimpor", custom: "Kustom",
                       skinsPage: "Kucing dan aksesori lainnya di meltycat.app", accessoryFile: "Ini aksesori. meltycat hanya menerima kucing utuh: pakaikan ke kucing di meltycat.app/skins, lalu bawa kucing itu ke sini."),
        "pt": SkinText(changeSkin: "Trocar skin…", dropHint: "Arraste um arquivo de skin para cá ou pressione ⌘V para colar o conteúdo",
                       chooseFile: "Escolher arquivo…", paste: "Colar", copyGuide: "Copiar guia para IA",
                       guideCopied: "Copiado. Envie o guia e uma foto do seu gato para uma IA e importe aqui o que ela gerar.",
                       delete: "Apagar", imported: "Importado", importFailed: "Não foi possível importar", custom: "Personalizados",
                       skinsPage: "Mais gatos e acessórios em meltycat.app", accessoryFile: "Isto é um acessório. O meltycat só importa gatos inteiros: coloque-o num gato em meltycat.app/skins e depois traga esse gato para cá."),
        "tr": SkinText(changeSkin: "Skin değiştir…", dropHint: "Bir skin dosyasını buraya sürükleyin veya içeriğini yapıştırmak için ⌘V’ye basın",
                       chooseFile: "Dosya seç…", paste: "Yapıştır", copyGuide: "Yapay zekâ rehberini kopyala",
                       guideCopied: "Kopyalandı. Rehberi ve kedinizin fotoğrafını bir yapay zekâya gönderin, sonra verdiği sonucu buraya aktarın.",
                       delete: "Sil", imported: "İçe aktarıldı", importFailed: "İçe aktarılamadı", custom: "Özel",
                       skinsPage: "Daha fazla kedi ve aksesuar: meltycat.app", accessoryFile: "Bu bir aksesuar. meltycat yalnızca kedinin tamamını içe aktarır: meltycat.app/skins’te bir kediye takın, sonra o kediyi buraya getirin."),
        "it": SkinText(changeSkin: "Cambia skin…", dropHint: "Trascina qui un file skin oppure premi ⌘V per incollarne il contenuto",
                       chooseFile: "Scegli file…", paste: "Incolla", copyGuide: "Copia guida per l’IA",
                       guideCopied: "Copiato. Invia la guida e una foto del tuo gatto a un’IA, poi importa qui ciò che ti restituisce.",
                       delete: "Elimina", imported: "Importato", importFailed: "Impossibile importare", custom: "Personalizzati",
                       skinsPage: "Altri gatti e accessori su meltycat.app", accessoryFile: "Questo è un accessorio. meltycat importa solo gatti interi: fallo indossare a un gatto su meltycat.app/skins, poi porta qui quel gatto."),
    ]
}

// The poof submenu: its title and the modes in PoofMode.allCases order.
struct PoofText {
    var title: String
    var modes: [String]
}

extension Language {
    var poofText: PoofText { Self.poofTexts[setting] ?? Self.poofTexts["en"]! }

    private static let poofTexts: [String: PoofText] = [
        "zh-CN": PoofText(title: "出场烟雾", modes: ["安静一分钟后才有", "每次都有", "关闭"]),
        "zh-TW": PoofText(title: "出場煙霧", modes: ["安靜一分鐘後才有", "每次都有", "關閉"]),
        "en": PoofText(title: "Poof Cloud", modes: ["After a Quiet Minute", "Every Time", "Off"]),
        "ja": PoofText(title: "登場の煙", modes: ["1分間静かになってから", "毎回", "オフ"]),
        "ko": PoofText(title: "등장 연기", modes: ["1분간 조용한 뒤에만", "매번", "끄기"]),
        "es": PoofText(title: "Nube de aparición", modes: ["Tras un minuto tranquilo", "Siempre", "Desactivada"]),
        "fr": PoofText(title: "Nuage d’apparition", modes: ["Après une minute calme", "Toujours", "Désactivé"]),
        "ru": PoofText(title: "Облачко появления", modes: ["После минуты затишья", "Всегда", "Выключено"]),
        "th": PoofText(title: "ควันตอนปรากฏตัว", modes: ["หลังเงียบไป 1 นาที", "ทุกครั้ง", "ปิด"]),
        "vi": PoofText(title: "Làn khói xuất hiện", modes: ["Sau một phút yên tĩnh", "Mỗi lần", "Tắt"]),
        "de": PoofText(title: "Auftrittswolke", modes: ["Nach einer ruhigen Minute", "Jedes Mal", "Aus"]),
        "id": PoofText(title: "Kepulan asap", modes: ["Setelah semenit tenang", "Setiap kali", "Mati"]),
        "pt": PoofText(title: "Nuvem de entrada", modes: ["Após um minuto calmo", "Sempre", "Desligada"]),
        "tr": PoofText(title: "Belirme bulutu", modes: ["Sakin bir dakikadan sonra", "Her seferinde", "Kapalı"]),
        "it": PoofText(title: "Nuvoletta d’entrata", modes: ["Dopo un minuto di calma", "Ogni volta", "Disattivata"]),
    ]
}

// Update menu items and alerts. {new} is the latest release, {current} the running version.
struct UpdateText {
    var checkNow: String
    var automatically: String
    var availableFormat: String
    var upToDateFormat: String
    var newerFormat: String
    var failed: String
    var download: String
    var later: String
    var ok: String

    func available(_ new: String) -> String { availableFormat.replacingOccurrences(of: "{new}", with: new) }
    func upToDate(_ current: String) -> String { upToDateFormat.replacingOccurrences(of: "{current}", with: current) }
    func newer(_ new: String, _ current: String) -> String {
        newerFormat.replacingOccurrences(of: "{new}", with: new).replacingOccurrences(of: "{current}", with: current)
    }
}

extension Language {
    var updateText: UpdateText { Self.updateTexts[setting] ?? Self.updateTexts["en"]! }

    private static let updateTexts: [String: UpdateText] = [
        "zh-CN": UpdateText(checkNow: "检查更新…", automatically: "自动检查更新", availableFormat: "有新版本：{new}…",
                            upToDateFormat: "meltycat {current} 已是最新版本。",
                            newerFormat: "meltycat {new} 已发布，你现在用的是 {current}。",
                            failed: "无法检查更新，请稍后再试。", download: "下载", later: "以后再说", ok: "好"),
        "zh-TW": UpdateText(checkNow: "檢查更新…", automatically: "自動檢查更新", availableFormat: "有新版本：{new}…",
                            upToDateFormat: "meltycat {current} 已是最新版本。",
                            newerFormat: "meltycat {new} 已發布，你目前使用的是 {current}。",
                            failed: "無法檢查更新，請稍後再試。", download: "下載", later: "稍後再說", ok: "好"),
        "en": UpdateText(checkNow: "Check for Updates…", automatically: "Check for Updates Automatically",
                         availableFormat: "Update Available: {new}…",
                         upToDateFormat: "meltycat {current} is the latest version.",
                         newerFormat: "meltycat {new} is available. You have {current}.",
                         failed: "Couldn't check for updates. Please try again later.", download: "Download",
                         later: "Later", ok: "OK"),
        "ja": UpdateText(checkNow: "アップデートを確認…", automatically: "アップデートを自動的に確認",
                         availableFormat: "新しいバージョン {new} があります…",
                         upToDateFormat: "meltycat {current} は最新バージョンです。",
                         newerFormat: "meltycat {new} が公開されています。現在のバージョンは {current} です。",
                         failed: "アップデートを確認できませんでした。しばらくしてからもう一度お試しください。",
                         download: "ダウンロード", later: "後で", ok: "OK"),
        "ko": UpdateText(checkNow: "업데이트 확인…", automatically: "자동으로 업데이트 확인",
                         availableFormat: "새 버전 {new} 사용 가능…",
                         upToDateFormat: "meltycat {current}은(는) 최신 버전입니다.",
                         newerFormat: "meltycat {new}이(가) 나왔습니다. 현재 버전은 {current}입니다.",
                         failed: "업데이트를 확인할 수 없습니다. 나중에 다시 시도하세요.", download: "다운로드",
                         later: "나중에", ok: "확인"),
        "es": UpdateText(checkNow: "Buscar actualizaciones…", automatically: "Buscar actualizaciones automáticamente",
                         availableFormat: "Actualización disponible: {new}…",
                         upToDateFormat: "meltycat {current} es la versión más reciente.",
                         newerFormat: "meltycat {new} ya está disponible. Tienes la {current}.",
                         failed: "No se pudo buscar actualizaciones. Inténtalo más tarde.", download: "Descargar",
                         later: "Más tarde", ok: "Aceptar"),
        "fr": UpdateText(checkNow: "Rechercher les mises à jour…",
                         automatically: "Rechercher automatiquement les mises à jour",
                         availableFormat: "Mise à jour disponible : {new}…",
                         upToDateFormat: "meltycat {current} est la dernière version.",
                         newerFormat: "meltycat {new} est disponible. Vous avez la {current}.",
                         failed: "Impossible de rechercher les mises à jour. Réessayez plus tard.",
                         download: "Télécharger", later: "Plus tard", ok: "OK"),
        "ru": UpdateText(checkNow: "Проверить обновления…", automatically: "Проверять обновления автоматически",
                         availableFormat: "Доступно обновление: {new}…",
                         upToDateFormat: "meltycat {current} — последняя версия.",
                         newerFormat: "Вышла meltycat {new}. У вас {current}.",
                         failed: "Не удалось проверить обновления. Попробуйте позже.", download: "Скачать",
                         later: "Позже", ok: "OK"),
        "th": UpdateText(checkNow: "ตรวจหาอัปเดต…", automatically: "ตรวจหาอัปเดตอัตโนมัติ",
                         availableFormat: "มีเวอร์ชันใหม่: {new}…",
                         upToDateFormat: "meltycat {current} เป็นเวอร์ชันล่าสุดแล้ว",
                         newerFormat: "meltycat {new} พร้อมให้ดาวน์โหลดแล้ว คุณใช้เวอร์ชัน {current} อยู่",
                         failed: "ตรวจหาอัปเดตไม่ได้ โปรดลองอีกครั้งภายหลัง", download: "ดาวน์โหลด",
                         later: "ไว้ทีหลัง", ok: "ตกลง"),
        "vi": UpdateText(checkNow: "Kiểm tra cập nhật…", automatically: "Tự động kiểm tra cập nhật",
                         availableFormat: "Có bản cập nhật: {new}…",
                         upToDateFormat: "meltycat {current} là phiên bản mới nhất.",
                         newerFormat: "Đã có meltycat {new}. Bạn đang dùng {current}.",
                         failed: "Không thể kiểm tra cập nhật. Vui lòng thử lại sau.", download: "Tải về",
                         later: "Để sau", ok: "OK"),
        "de": UpdateText(checkNow: "Nach Updates suchen…", automatically: "Automatisch nach Updates suchen",
                         availableFormat: "Update verfügbar: {new}…",
                         upToDateFormat: "meltycat {current} ist die neueste Version.",
                         newerFormat: "meltycat {new} ist verfügbar. Du hast {current}.",
                         failed: "Konnte nicht nach Updates suchen. Bitte versuche es später erneut.",
                         download: "Laden", later: "Später", ok: "OK"),
        "id": UpdateText(checkNow: "Periksa Pembaruan…", automatically: "Periksa Pembaruan Secara Otomatis",
                         availableFormat: "Pembaruan tersedia: {new}…",
                         upToDateFormat: "meltycat {current} adalah versi terbaru.",
                         newerFormat: "meltycat {new} sudah tersedia. Versi Anda {current}.",
                         failed: "Tidak dapat memeriksa pembaruan. Coba lagi nanti.", download: "Unduh",
                         later: "Nanti", ok: "OK"),
        "pt": UpdateText(checkNow: "Procurar atualizações…", automatically: "Procurar atualizações automaticamente",
                         availableFormat: "Atualização disponível: {new}…",
                         upToDateFormat: "meltycat {current} é a versão mais recente.",
                         newerFormat: "meltycat {new} já está disponível. Você tem a {current}.",
                         failed: "Não foi possível procurar atualizações. Tente novamente mais tarde.",
                         download: "Baixar", later: "Mais tarde", ok: "OK"),
        "tr": UpdateText(checkNow: "Güncellemeleri Denetle…", automatically: "Güncellemeleri Otomatik Denetle",
                         availableFormat: "Güncelleme var: {new}…",
                         upToDateFormat: "meltycat {current} en son sürüm.",
                         newerFormat: "meltycat {new} çıktı. Sizdeki sürüm {current}.",
                         failed: "Güncellemeler denetlenemedi. Lütfen daha sonra tekrar deneyin.", download: "İndir",
                         later: "Sonra", ok: "Tamam"),
        "it": UpdateText(checkNow: "Controlla aggiornamenti…", automatically: "Controlla aggiornamenti automaticamente",
                         availableFormat: "Aggiornamento disponibile: {new}…",
                         upToDateFormat: "meltycat {current} è la versione più recente.",
                         newerFormat: "meltycat {new} è disponibile. Hai la {current}.",
                         failed: "Impossibile controllare gli aggiornamenti. Riprova più tardi.", download: "Scarica",
                         later: "Più tardi", ok: "OK"),
    ]
}

// The Encounters window. {tool} is a tool's name, {when} is justNow or minutesAgo, {n} a whole number of minutes.
struct EncountersText {
    var menuTitle: String
    var off: String
    var on: String
    var asleep: String
    var cameWithFormat: String
    var notHeard: String
    var heardFormat: String
    var justNow: String
    var minutesAgoFormat: String
    var copyGuide: String
    var copied: String

    func cameWith(_ tool: String) -> String { cameWithFormat.replacingOccurrences(of: "{tool}", with: tool) }
    func heard(_ tool: String, minutes: Int) -> String {
        let when = minutes < 1 ? justNow : minutesAgoFormat.replacingOccurrences(of: "{n}", with: String(minutes))
        return heardFormat.replacingOccurrences(of: "{tool}", with: tool).replacingOccurrences(of: "{when}", with: when)
    }
}

extension Language {
    var encountersText: EncountersText { Self.encountersTexts[setting] ?? Self.encountersTexts["en"]! }

    private static let encountersTexts: [String: EncountersText] = [
        "zh-CN": EncountersText(menuTitle: "际遇…", off: "已关闭", on: "已开启：小猫睡着后，螃蟹可能会来", asleep: "小猫睡着了，螃蟹来了", cameWithFormat: "螃蟹跟着 {tool} 来了", notHeard: "还没收到 Claude Code 或 Codex 的信号", heardFormat: "上次收到 {tool} 的信号：{when}", justNow: "刚刚", minutesAgoFormat: "{n} 分钟前", copyGuide: "复制安装指南", copied: "已复制"),
        "zh-TW": EncountersText(menuTitle: "際遇…", off: "已關閉", on: "已開啟：小貓睡著後，螃蟹可能會來", asleep: "小貓睡著了，螃蟹來了", cameWithFormat: "螃蟹跟著 {tool} 來了", notHeard: "還沒收到 Claude Code 或 Codex 的訊號", heardFormat: "上次收到 {tool} 的訊號：{when}", justNow: "剛剛", minutesAgoFormat: "{n} 分鐘前", copyGuide: "複製安裝指南", copied: "已複製"),
        "en": EncountersText(menuTitle: "Encounters…", off: "Off", on: "On: the crab may come once the cat falls asleep", asleep: "The cat is asleep, and the crab is here", cameWithFormat: "The crab came with {tool}", notHeard: "No signal from Claude Code or Codex yet", heardFormat: "Last signal from {tool}: {when}", justNow: "just now", minutesAgoFormat: "{n} min ago", copyGuide: "Copy Install Guide", copied: "Copied"),
        "ja": EncountersText(menuTitle: "出会い…", off: "オフ", on: "オン：猫が眠ると、カニが来るかもしれません", asleep: "カニが来ています：猫が眠っています", cameWithFormat: "{tool} と一緒にカニが来ました", notHeard: "Claude Code や Codex からの信号はまだありません", heardFormat: "{tool} からの最後の信号：{when}", justNow: "たった今", minutesAgoFormat: "{n} 分前", copyGuide: "インストールガイドをコピー", copied: "コピーしました"),
        "ko": EncountersText(menuTitle: "만남…", off: "꺼짐", on: "켜짐: 고양이가 잠들면 게가 올지도 몰라요", asleep: "게가 왔어요: 고양이가 자고 있어요", cameWithFormat: "{tool}와(과) 함께 게가 왔어요", notHeard: "아직 Claude Code나 Codex의 신호가 없습니다", heardFormat: "{tool}의 마지막 신호: {when}", justNow: "방금", minutesAgoFormat: "{n}분 전", copyGuide: "설치 가이드 복사", copied: "복사됨"),
        "es": EncountersText(menuTitle: "Encuentros…", off: "Desactivado", on: "Activado: el cangrejo puede venir cuando el gato se duerma", asleep: "El cangrejo está aquí: el gato duerme", cameWithFormat: "El cangrejo vino con {tool}", notHeard: "Aún no hay señal de Claude Code ni de Codex", heardFormat: "Última señal de {tool}: {when}", justNow: "ahora mismo", minutesAgoFormat: "hace {n} min", copyGuide: "Copiar guía de instalación", copied: "Copiada"),
        "fr": EncountersText(menuTitle: "Rencontres…", off: "Désactivé", on: "Activé : le crabe peut venir quand le chat s’endort", asleep: "Le crabe est là : le chat dort", cameWithFormat: "Le crabe est venu avec {tool}", notHeard: "Aucun signal de Claude Code ou de Codex pour l’instant", heardFormat: "Dernier signal de {tool} : {when}", justNow: "à l’instant", minutesAgoFormat: "il y a {n} min", copyGuide: "Copier le guide d’installation", copied: "Copié"),
        "ru": EncountersText(menuTitle: "Встречи…", off: "Выключено", on: "Включено: краб может прийти, когда кошка уснёт", asleep: "Краб здесь: кошка спит", cameWithFormat: "Краб пришёл вместе с {tool}", notHeard: "Сигналов от Claude Code или Codex пока нет", heardFormat: "Последний сигнал от {tool}: {when}", justNow: "только что", minutesAgoFormat: "{n} мин назад", copyGuide: "Скопировать инструкцию по установке", copied: "Скопировано"),
        "th": EncountersText(menuTitle: "การพบปะ…", off: "ปิด", on: "เปิด: ปูอาจมาเมื่อแมวหลับ", asleep: "ปูมาแล้ว: แมวกำลังหลับ", cameWithFormat: "ปูมากับ {tool}", notHeard: "ยังไม่ได้รับสัญญาณจาก Claude Code หรือ Codex", heardFormat: "สัญญาณล่าสุดจาก {tool}: {when}", justNow: "เมื่อสักครู่", minutesAgoFormat: "{n} นาทีที่แล้ว", copyGuide: "คัดลอกคู่มือการติดตั้ง", copied: "คัดลอกแล้ว"),
        "vi": EncountersText(menuTitle: "Cuộc gặp gỡ…", off: "Tắt", on: "Bật: cua có thể tới khi mèo ngủ", asleep: "Cua đang ở đây: mèo đang ngủ", cameWithFormat: "Cua tới cùng {tool}", notHeard: "Chưa nhận được tín hiệu từ Claude Code hoặc Codex", heardFormat: "Tín hiệu gần nhất từ {tool}: {when}", justNow: "vừa xong", minutesAgoFormat: "{n} phút trước", copyGuide: "Sao chép hướng dẫn cài đặt", copied: "Đã sao chép"),
        "de": EncountersText(menuTitle: "Begegnungen…", off: "Aus", on: "An: Die Krabbe kann kommen, sobald die Katze schläft", asleep: "Die Krabbe ist da: Die Katze schläft", cameWithFormat: "Die Krabbe kam mit {tool}", notHeard: "Noch kein Signal von Claude Code oder Codex", heardFormat: "Letztes Signal von {tool}: {when}", justNow: "gerade eben", minutesAgoFormat: "vor {n} Min.", copyGuide: "Installationsanleitung kopieren", copied: "Kopiert"),
        "id": EncountersText(menuTitle: "Pertemuan…", off: "Mati", on: "Aktif: kepiting mungkin datang saat kucing tertidur", asleep: "Kepiting datang: kucing sedang tidur", cameWithFormat: "Kepiting datang bersama {tool}", notHeard: "Belum ada sinyal dari Claude Code atau Codex", heardFormat: "Sinyal terakhir dari {tool}: {when}", justNow: "baru saja", minutesAgoFormat: "{n} menit lalu", copyGuide: "Salin panduan pemasangan", copied: "Disalin"),
        "pt": EncountersText(menuTitle: "Encontros…", off: "Desligado", on: "Ligado: o caranguejo pode vir quando o gato dormir", asleep: "O caranguejo está aqui: o gato está dormindo", cameWithFormat: "O caranguejo veio com {tool}", notHeard: "Ainda nenhum sinal do Claude Code ou do Codex", heardFormat: "Último sinal de {tool}: {when}", justNow: "agora mesmo", minutesAgoFormat: "há {n} min", copyGuide: "Copiar guia de instalação", copied: "Copiado"),
        "tr": EncountersText(menuTitle: "Karşılaşmalar…", off: "Kapalı", on: "Açık: kedi uyuyunca yengeç gelebilir", asleep: "Yengeç burada: kedi uyuyor", cameWithFormat: "Yengeç {tool} ile geldi", notHeard: "Henüz Claude Code veya Codex’ten sinyal yok", heardFormat: "{tool} kaynağından son sinyal: {when}", justNow: "az önce", minutesAgoFormat: "{n} dk önce", copyGuide: "Kurulum kılavuzunu kopyala", copied: "Kopyalandı"),
        "it": EncountersText(menuTitle: "Incontri…", off: "Disattivato", on: "Attivo: il granchio può arrivare quando il gatto si addormenta", asleep: "Il granchio è qui: il gatto dorme", cameWithFormat: "Il granchio è arrivato con {tool}", notHeard: "Ancora nessun segnale da Claude Code o Codex", heardFormat: "Ultimo segnale da {tool}: {when}", justNow: "proprio ora", minutesAgoFormat: "{n} min fa", copyGuide: "Copia la guida all’installazione", copied: "Copiata"),
    ]
}

// The music item, the line under it while it's on, naming the players it listens to, and the note shown when a
// player plays but nothing is heard, which opens the privacy settings.
struct MusicText {
    var nodAlong: String
    var players: String
    var cantHear: String
}

extension Language {
    var musicText: MusicText { Self.musicTexts[setting] ?? Self.musicTexts["en"]! }

    private static let musicTexts: [String: MusicText] = [
        "zh-CN": MusicText(nodAlong: "跟着音乐点头", players: "支持 Spotify、网易云、QQ 音乐等", cantHear: "听不到音乐：检查录音权限…"),
        "zh-TW": MusicText(nodAlong: "跟著音樂點頭", players: "支援 Spotify、網易雲、QQ 音樂等", cantHear: "聽不到音樂：檢查錄音權限…"),
        "en": MusicText(nodAlong: "Nod Along to Music", players: "Spotify and other music apps",
                        cantHear: "Can't Hear the Music: Check Permissions…"),
        "ja": MusicText(nodAlong: "音楽に合わせてうなずく", players: "Spotify などの音楽アプリに対応", cantHear: "音楽が聞こえません：アクセス権を確認…"),
        "ko": MusicText(nodAlong: "음악에 맞춰 고개 끄덕이기", players: "Spotify 등 음악 앱 지원", cantHear: "음악이 들리지 않음: 권한 확인…"),
        "es": MusicText(nodAlong: "Seguir el ritmo de la música", players: "Spotify y otras apps de música",
                        cantHear: "No se oye la música: revisar permisos…"),
        "fr": MusicText(nodAlong: "Hocher la tête en musique", players: "Spotify et d’autres apps de musique",
                        cantHear: "Musique inaudible : vérifier les autorisations…"),
        "ru": MusicText(nodAlong: "Кивать под музыку", players: "Spotify и другие музыкальные приложения",
                        cantHear: "Музыку не слышно: проверить разрешения…"),
        "th": MusicText(nodAlong: "พยักหน้าตามเพลง", players: "Spotify และแอปเพลงอื่นๆ",
                        cantHear: "ไม่ได้ยินเพลง: ตรวจสอบสิทธิ์…"),
        "vi": MusicText(nodAlong: "Gật gù theo nhạc", players: "Spotify và các ứng dụng nghe nhạc khác",
                        cantHear: "Không nghe được nhạc: kiểm tra quyền…"),
        "de": MusicText(nodAlong: "Zur Musik mitnicken", players: "Spotify und andere Musik-Apps",
                        cantHear: "Musik nicht hörbar: Berechtigungen prüfen …"),
        "id": MusicText(nodAlong: "Mengangguk mengikuti musik", players: "Spotify dan aplikasi musik lainnya",
                        cantHear: "Musik tidak terdengar: periksa izin…"),
        "pt": MusicText(nodAlong: "Acompanhar a música com a cabeça", players: "Spotify e outros apps de música",
                        cantHear: "Não se ouve a música: verificar permissões…"),
        "tr": MusicText(nodAlong: "Müzikle kafa salla", players: "Spotify ve diğer müzik uygulamaları",
                        cantHear: "Müzik duyulmuyor: izinleri kontrol et…"),
        "it": MusicText(nodAlong: "Muovi la testa a ritmo di musica", players: "Spotify e altre app di musica",
                        cantHear: "La musica non si sente: controlla i permessi…"),
    ]
}

// Opening at login: the menu item, and what to do when macOS runs the app from a temporary copy.
struct LoginText {
    var openAtLogin: String
    var moveFirst: String
}

extension Language {
    var loginText: LoginText { Self.loginTexts[setting] ?? Self.loginTexts["en"]! }

    private static let loginTexts: [String: LoginText] = [
        "zh-CN": LoginText(openAtLogin: "登录时打开", moveFirst: "要在登录时打开 meltycat，请先把它移到「应用程序」文件夹，再从那里打开。"),
        "zh-TW": LoginText(openAtLogin: "登入時打開", moveFirst: "要在登入時打開 meltycat，請先把它移到「應用程式」檔案夾，再從那裡打開。"),
        "en": LoginText(openAtLogin: "Open at Login", moveFirst: "To open meltycat at login, first move it to the Applications folder and open it from there."),
        "ja": LoginText(openAtLogin: "ログイン時に開く", moveFirst: "ログイン時に meltycat を開くには、まず「アプリケーション」フォルダに移動して、そこから開いてください。"),
        "ko": LoginText(openAtLogin: "로그인 시 열기", moveFirst: "로그인할 때 meltycat을 열려면 먼저 ‘응용 프로그램’ 폴더로 옮긴 뒤 거기서 여세요."),
        "es": LoginText(openAtLogin: "Abrir al iniciar sesión", moveFirst: "Para abrir meltycat al iniciar sesión, primero muévelo a la carpeta Aplicaciones y ábrelo desde ahí."),
        "fr": LoginText(openAtLogin: "Ouvrir à l’ouverture de session", moveFirst: "Pour ouvrir meltycat à l’ouverture de session, déplacez-le d’abord dans le dossier Applications et ouvrez-le depuis là."),
        "ru": LoginText(openAtLogin: "Открывать при входе", moveFirst: "Чтобы meltycat открывался при входе, сначала переместите его в папку «Программы» и откройте оттуда."),
        "th": LoginText(openAtLogin: "เปิดเมื่อเข้าสู่ระบบ", moveFirst: "หากต้องการให้ meltycat เปิดเมื่อเข้าสู่ระบบ ให้ย้ายไปไว้ในโฟลเดอร์แอปพลิเคชันก่อน แล้วเปิดจากที่นั่น"),
        "vi": LoginText(openAtLogin: "Mở khi đăng nhập", moveFirst: "Để mở meltycat khi đăng nhập, trước tiên hãy chuyển nó vào thư mục Ứng dụng rồi mở từ đó."),
        "de": LoginText(openAtLogin: "Bei der Anmeldung öffnen", moveFirst: "Damit meltycat bei der Anmeldung startet, bewege es zuerst in den Ordner „Programme“ und öffne es von dort."),
        "id": LoginText(openAtLogin: "Buka saat masuk", moveFirst: "Agar meltycat terbuka saat masuk, pindahkan dulu ke folder Aplikasi lalu buka dari sana."),
        "pt": LoginText(openAtLogin: "Abrir ao iniciar sessão", moveFirst: "Para abrir o meltycat ao iniciar sessão, mova-o primeiro para a pasta Aplicações e abra-o a partir daí."),
        "tr": LoginText(openAtLogin: "Girişte aç", moveFirst: "meltycat’in girişte açılması için önce onu Uygulamalar klasörüne taşıyın ve oradan açın."),
        "it": LoginText(openAtLogin: "Apri al login", moveFirst: "Per aprire meltycat al login, spostalo prima nella cartella Applicazioni e aprilo da lì."),
    ]
}

// The Settings window: its menu item and the size slider's label. Its other rows reuse the menu's own words.
struct SettingsText {
    var menuTitle: String
    var size: String
}

extension Language {
    var settingsText: SettingsText { Self.settingsTexts[setting] ?? Self.settingsTexts["en"]! }

    private static let settingsTexts: [String: SettingsText] = [
        "zh-CN": SettingsText(menuTitle: "设置…", size: "大小"),
        "zh-TW": SettingsText(menuTitle: "設定…", size: "大小"),
        "en": SettingsText(menuTitle: "Settings…", size: "Size"),
        "ja": SettingsText(menuTitle: "設定…", size: "大きさ"),
        "ko": SettingsText(menuTitle: "설정…", size: "크기"),
        "es": SettingsText(menuTitle: "Ajustes…", size: "Tamaño"),
        "fr": SettingsText(menuTitle: "Réglages…", size: "Taille"),
        "ru": SettingsText(menuTitle: "Настройки…", size: "Размер"),
        "th": SettingsText(menuTitle: "การตั้งค่า…", size: "ขนาด"),
        "vi": SettingsText(menuTitle: "Cài đặt…", size: "Kích thước"),
        "de": SettingsText(menuTitle: "Einstellungen…", size: "Größe"),
        "id": SettingsText(menuTitle: "Pengaturan…", size: "Ukuran"),
        "pt": SettingsText(menuTitle: "Ajustes…", size: "Tamanho"),
        "tr": SettingsText(menuTitle: "Ayarlar…", size: "Boyut"),
        "it": SettingsText(menuTitle: "Impostazioni…", size: "Dimensione"),
    ]
}
