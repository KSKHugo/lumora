/* Lumora – alle Texte der Oberfläche in Deutsch, Englisch, Spanisch, Französisch und Japanisch.
 * MIT-Lizenz.
 *
 * X(Kennung, Deutsch, English, Español, Français, 日本語)
 *
 * Wird mehrfach eingebunden (siehe lang.h/lang.c). tools/fontgen/make_font.py liest diese Datei
 * und nimmt alle hier vorkommenden Zeichen in die Schrift auf – neue Zeichen (etwa weitere
 * Kanji) erscheinen erst nach erneutem Erzeugen von src/ui/font_data.h.
 * Formatangaben (%d, %s) müssen in allen Sprachen in derselben Reihenfolge stehen. */

/* ---------------------------------------------------------------- Allgemein */
X(T_OK,              "OK", "OK", "Aceptar", "OK", "OK")
X(T_OPEN,            "Öffnen", "Open", "Abrir", "Ouvrir", "開く")
X(T_QUIT,            "Beenden", "Quit", "Salir", "Quitter", "終了")
X(T_BACK,            "Zurück", "Back", "Atrás", "Retour", "戻る")
X(T_PLAY,            "Spielen", "Play", "Jugar", "Jouer", "プレイ")
X(T_START,           "Starten", "Start", "Iniciar", "Lancer", "起動")
X(T_DETAILS,         "Details", "Details", "Detalles", "Détails", "詳細")
X(T_SELECT,          "Auswählen", "Select", "Elegir", "Choisir", "決定")
X(T_CHANGE,          "Ändern", "Change", "Cambiar", "Modifier", "変更")
X(T_ON,              "Ein", "On", "Sí", "Oui", "オン")
X(T_OFF,             "Aus", "Off", "No", "Non", "オフ")
X(T_LR_PAGE,         "L/R blättern", "L/R: page", "L/R: pasar página", "L/R : page", "L/R：ページ送り")
X(T_GAMES_1,         "%d Spiel", "%d game", "%d juego", "%d jeu", "%d本")
X(T_GAMES_N,         "%d Spiele", "%d games", "%d juegos", "%d jeux", "%d本")
X(T_STATES_1,        "%d Spielstand", "%d save state", "%d partida guardada", "%d sauvegarde", "セーブ%d件")
X(T_STATES_N,        "%d Spielstände", "%d save states", "%d partidas guardadas", "%d sauvegardes", "セーブ%d件")
X(T_PLAYERS,         "%s Spieler", "%s players", "%s jugadores", "%s joueurs", "%s人")
X(T_ERROR_CODE,      "Fehlercode 0x%08X", "Error code 0x%08X", "Código de error 0x%08X", "Code d’erreur 0x%08X", "エラーコード 0x%08X")
X(T_VERSION,         "Version %s", "Version %s", "Versión %s", "Version %s", "バージョン %s")

/* ---------------------------------------------------------------- Systeme */
X(T_SYS_FAV,         "Favoriten", "Favorites", "Favoritos", "Favoris", "お気に入り")
X(T_SYS_FAV_SUB,     "alle Systeme", "all systems", "todos los sistemas", "tous les systèmes", "全システム")
X(T_SYS_PSP,         "PSP-Spiele", "PSP Games", "Juegos de PSP", "Jeux PSP", "PSPゲーム")
X(T_VIA_CFW,         "über Custom Firmware", "via custom firmware", "mediante custom firmware", "via custom firmware", "カスタムファームウェア経由")
X(T_VIA_POPS,        "POPS der PSP", "PSP’s POPS", "POPS de la PSP", "POPS de la PSP", "PSPのPOPS")

/* ---------------------------------------------------------------- Startbildschirm */
X(T_RECENT,          "ZULETZT GESPIELT", "RECENTLY PLAYED", "JUGADOS RECIENTEMENTE", "JOUÉS RÉCEMMENT", "最近プレイしたゲーム")
X(T_RECENT_NONE,     "Noch nichts gespielt – wähle ein System und starte ein Spiel.",
                     "Nothing played yet – pick a system and start a game.",
                     "Aún no has jugado – elige un sistema e inicia un juego.",
                     "Aucune partie récente – choisissez un système et lancez un jeu.",
                     "まだプレイ履歴がありません。システムを選んでゲームを起動してください。")
X(T_NO_GAMES_COPY,   "Noch keine Spiele – kopiere sie nach ms0:/LUMORA/ROMS/%s",
                     "No games yet – copy them to ms0:/LUMORA/ROMS/%s",
                     "Aún no hay juegos – cópialos en ms0:/LUMORA/ROMS/%s",
                     "Aucun jeu – copiez-les dans ms0:/LUMORA/ROMS/%s",
                     "ゲームがありません。ms0:/LUMORA/ROMS/%s にコピーしてください")
X(T_NO_GAMES_PS1,    "Noch keine Spiele – PS1-EBOOTs nach ms0:/PSP/GAME",
                     "No games yet – PS1 EBOOTs go to ms0:/PSP/GAME",
                     "Aún no hay juegos – EBOOT de PS1 en ms0:/PSP/GAME",
                     "Aucun jeu – EBOOT PS1 dans ms0:/PSP/GAME",
                     "ゲームがありません。PS1のEBOOTは ms0:/PSP/GAME へ")
X(T_NO_GAMES_ISO,    "Noch keine Spiele – ISO/CSO nach ms0:/ISO",
                     "No games yet – ISO/CSO go to ms0:/ISO",
                     "Aún no hay juegos – ISO/CSO en ms0:/ISO",
                     "Aucun jeu – ISO/CSO dans ms0:/ISO",
                     "ゲームがありません。ISO/CSOは ms0:/ISO へ")
X(T_NO_FAVS,         "Noch keine Favoriten – drücke □ in einer Spieleliste",
                     "No favorites yet – press □ in any game list",
                     "Aún no hay favoritos – pulsa □ en una lista de juegos",
                     "Aucun favori – appuyez sur □ dans une liste de jeux",
                     "お気に入りはまだありません。ゲーム一覧で□を押してください")
X(T_HINT_SETTINGS,   "START: Einstellungen", "START: Settings", "START: Ajustes", "START : Réglages", "START：設定")
X(T_HINT_RECENT,     "↓ Zuletzt gespielt", "↓ Recently played", "↓ Recientes", "↓ Récents", "↓ 最近のゲーム")
X(T_RECENT_RING,     "↑ am Listenanfang · ↓ am Listenende", "↑ at top of list · ↓ at end of list", "↑ al inicio de la lista · ↓ al final", "↑ en début de liste · ↓ en fin de liste", "リストの先頭で↑・最後で↓")

/* ---------------------------------------------------------------- Suche */
X(T_SEARCH,          "Suche", "Search", "Búsqueda", "Recherche", "検索")
X(T_SEARCH_PROMPT,   "Name oder Stichwort eingeben …", "Type a name or keyword …", "Escribe un nombre o una palabra …", "Saisissez un nom ou un mot-clé …", "ゲーム名やキーワードを入力 …")
X(T_SEARCH_TIP,      "Sucht in Namen und Beschreibungen aller Systeme", "Searches names and descriptions on every system", "Busca en nombres y descripciones de todos los sistemas", "Cherche dans les noms et descriptions de tous les systèmes", "全システムの名前と説明を検索")
X(T_SEARCH_HITS,     "TREFFER", "MATCHES", "RESULTADOS", "RÉSULTATS", "検索結果")
X(T_SEARCH_NONE,     "Keine Treffer", "No matches", "Sin resultados", "Aucun résultat", "見つかりません")
X(T_SEARCH_MORE,     "+ %d weitere", "+ %d more", "+ %d más", "+ %d de plus", "ほか%d件")
X(T_KEY_TYPE,        "Eingeben", "Type", "Escribir", "Saisir", "入力")
X(T_KEY_DEL,         "Löschen", "Delete", "Borrar", "Effacer", "削除")
X(T_KEY_SPACE,       "Leer", "Space", "Espacio", "Espace", "スペース")
X(T_KEY_CLEAR,       "Alles löschen", "Clear", "Borrar todo", "Tout effacer", "全消去")
X(T_KEY_OK,          "Ergebnisse zeigen", "Show results", "Ver resultados", "Voir les résultats", "結果を表示")
X(T_HINT_RESULTS,    "START: Ergebnisse", "START: Results", "START: Resultados", "START : Résultats", "START：結果")

/* ---------------------------------------------------------------- Spieleliste und Details */
X(T_NO_GAMES_FOUND,  "Noch keine Spiele gefunden", "No games found yet", "Aún no se han encontrado juegos", "Aucun jeu trouvé", "ゲームが見つかりません")
X(T_COPY_HERE,       "Kopiere deine Spiele in diesen Ordner:", "Copy your games to this folder:", "Copia tus juegos en esta carpeta:", "Copiez vos jeux dans ce dossier :", "ゲームをこのフォルダーにコピーしてください：")
X(T_SYNC_HINT,       "Infos & Cover: Lumora Sync am Computer", "Info & covers: Lumora Sync on your computer", "Info y carátulas: Lumora Sync en el ordenador", "Infos et jaquettes : Lumora Sync sur l’ordinateur", "情報とカバー：PCでLumora Sync")
X(T_DESC_IN_DETAILS, "Beschreibung unter Details", "Description under Details", "Descripción en Detalles", "Description dans Détails", "説明は詳細画面で")
X(T_FAVORITE,        "Favorit", "Favorite", "Favorito", "Favori", "お気に入り")
X(T_FAV_ADDED,       "Zu den Favoriten hinzugefügt", "Added to favorites", "Añadido a favoritos", "Ajouté aux favoris", "お気に入りに追加しました")
X(T_FAV_REMOVED,     "Aus den Favoriten entfernt", "Removed from favorites", "Quitado de favoritos", "Retiré des favoris", "お気に入りから削除しました")
X(T_FAV_FULL,        "Favoritenliste ist voll", "Favorites list is full", "La lista de favoritos está llena", "La liste des favoris est pleine", "お気に入りがいっぱいです")
X(T_NO_DESC,         "Keine Beschreibung gefunden.", "No description found.", "No se ha encontrado ninguna descripción.", "Aucune description trouvée.", "説明が見つかりません。")
X(T_NO_INFO,         "Noch keine Infos – Lumora Sync am Computer ausführen.", "No info yet – run Lumora Sync on your computer.", "Aún no hay información – ejecuta Lumora Sync en el ordenador.", "Pas encore d’infos – lancez Lumora Sync sur l’ordinateur.", "情報がありません。PCでLumora Syncを実行してください。")
X(T_TEXT_SOURCE,     "Text: %s", "Text: %s", "Texto: %s", "Texte : %s", "テキスト：%s")
X(T_SCROLL_TEXT,     "Hoch/Runter: Text blättern", "Up/Down: scroll text", "Arriba/Abajo: desplazar", "Haut/Bas : faire défiler", "上下：テキストをスクロール")

/* ---------------------------------------------------------------- PSP-Spiele */
X(T_NO_GAMES_CAT,    "Keine Spiele in dieser Kategorie", "No games in this category", "No hay juegos en esta categoría", "Aucun jeu dans cette catégorie", "このカテゴリーにはゲームがありません")
X(T_DIRS_PSP,        "ISO/CSO nach ms0:/ISO, PSN-Spiele nach ms0:/PSP/GAME", "ISO/CSO to ms0:/ISO, PSN games to ms0:/PSP/GAME", "ISO/CSO en ms0:/ISO, juegos PSN en ms0:/PSP/GAME", "ISO/CSO dans ms0:/ISO, jeux PSN dans ms0:/PSP/GAME", "ISO/CSOは ms0:/ISO、PSNのゲームは ms0:/PSP/GAME へ")
X(T_DIRS_EBOOT,      "EBOOTs nach ms0:/PSP/GAME", "EBOOTs go to ms0:/PSP/GAME", "EBOOT en ms0:/PSP/GAME", "EBOOT dans ms0:/PSP/GAME", "EBOOTは ms0:/PSP/GAME へ")
X(T_SFO_INFO,        "Daten aus PARAM.SFO · ICON0 · PIC1", "Data from PARAM.SFO · ICON0 · PIC1", "Datos de PARAM.SFO · ICON0 · PIC1", "Données de PARAM.SFO · ICON0 · PIC1", "PARAM.SFO・ICON0・PIC1 の情報")
X(T_NEED_CFW_SHORT,  "Starten braucht eine Custom Firmware (ARK-5)", "Launching needs custom firmware (ARK-5)", "Para iniciar hace falta custom firmware (ARK-5)", "Le lancement nécessite un custom firmware (ARK-5)", "起動にはカスタムファームウェア（ARK-5）が必要です")
X(T_LR_CATEGORY,     "L/R Kategorie", "L/R: category", "L/R: categoría", "L/R : catégorie", "L/R：カテゴリー")
X(T_CFW_NEEDED,      "Custom Firmware benötigt", "Custom firmware required", "Se necesita custom firmware", "Custom firmware requis", "カスタムファームウェアが必要です")
X(T_CFW_NEEDED_TEXT, "PSP-, PS1- und Homebrew-Spiele startet Lumora über ARK-5.", "Lumora launches PSP, PS1 and homebrew games through ARK-5.", "Lumora inicia juegos de PSP, PS1 y homebrew mediante ARK-5.", "Lumora lance les jeux PSP, PS1 et homebrew via ARK-5.", "PSP・PS1・自作ソフトはARK-5経由で起動します。")
X(T_GAME_START_FAILED, "Spiel konnte nicht gestartet werden", "The game could not be started", "No se pudo iniciar el juego", "Impossible de lancer le jeu", "ゲームを起動できませんでした")
X(T_EMU_NOT_FOUND,   "Emulator nicht gefunden", "Emulator not found", "No se encuentra el emulador", "Émulateur introuvable", "エミュレーターが見つかりません")
X(T_EMU_START_FAILED, "Emulator konnte nicht gestartet werden", "The emulator could not be started", "No se pudo iniciar el emulador", "Impossible de lancer l’émulateur", "エミュレーターを起動できませんでした")
X(T_GAME_MISSING,    "Spiel nicht mehr vorhanden", "Game no longer available", "El juego ya no está disponible", "Jeu introuvable", "ゲームが見つかりません")
X(T_STARTING,        "Starte …", "Starting …", "Iniciando…", "Lancement…", "起動中…")
X(T_READING_MS,      "Memory Stick wird gelesen …", "Reading Memory Stick …", "Leyendo Memory Stick…", "Lecture du Memory Stick…", "メモリースティックを読み込み中…")

/* ---------------------------------------------------------------- Einstellungen */
X(T_SETTINGS,        "Einstellungen", "Settings", "Ajustes", "Réglages", "設定")
X(T_LANGUAGE,        "Sprache", "Language", "Idioma", "Langue", "言語")
X(T_LANG_SYSTEM,     "System", "System", "Sistema", "Système", "本体設定")
X(T_AUTOSTART,       "Beim Einschalten starten", "Start when PSP turns on", "Iniciar al encender", "Lancer au démarrage", "電源オン時に起動")
X(T_AUTOSTART_D1,    "Lumora startet automatisch, wenn du die PSP einschaltest.", "Lumora starts automatically when you switch on the PSP.", "Lumora se inicia solo al encender la PSP.", "Lumora se lance automatiquement à l’allumage de la PSP.", "PSPの電源を入れると、Lumoraが自動で起動します。")
X(T_AUTOSTART_D2,    "Beenden führt zum XMB. L beim Start halten: überspringen.", "Quitting goes to the XMB. Hold L at startup to skip.", "Al salir vuelves al XMB. Mantén L al encender para omitirlo.", "Quitter ramène au XMB. Maintenez L au démarrage pour l’éviter.", "終了するとXMBに戻ります。起動時にLを押し続けるとスキップ。")
X(T_UI_VIEW,         "Ansicht", "View", "Vista", "Affichage", "表示")
X(T_UI_CLASSIC,      "Klassisch", "Classic", "Clásica", "Classique", "クラシック")
X(T_UI_BLADES,       "Blades", "Blades", "Blades", "Blades", "ブレード")
X(T_UI_VIEW_D1,      "Blades: Jedes System hat ein eigenes Blatt mit seiner Spieleliste.", "Blades: every system gets its own blade with its game list.", "Blades: cada sistema tiene su propia hoja con su lista de juegos.", "Blades : chaque système a son propre volet avec sa liste de jeux.", "ブレード：システムにブレードがあり、ゲーム一覧を表示します。")
X(T_UI_VIEW_D2,      "Mit L und R wechselst du zwischen den Systemen.", "Use L and R to switch between systems.", "Cambia de sistema con L y R.", "Changez de système avec L et R.", "LとRでシステムを変更します。")
X(T_UI_SOUND,        "Klänge", "Sounds", "Sonidos", "Sons", "サウンド")
X(T_UI_SOUND_D,      "Wischklang beim Wechsel des Systems.", "Swoosh when switching systems.", "Sonido al cambiar de sistema.", "Son lors du changement de système.", "システムを変更するときのサウンドです。")
X(T_LR_SYSTEM,       "L/R: System", "L/R: system", "L/R: sistema", "L/R : système", "L/R：システム")
X(T_SELECT_SEARCH,   "SELECT: Suchen", "SELECT: Search", "SELECT: Buscar", "SELECT : Chercher", "SELECT：検索")
X(T_AUTOSTART_NOCFW, "Nur mit Custom Firmware (ARK-5) möglich.", "Only available with custom firmware (ARK-5).", "Solo disponible con custom firmware (ARK-5).", "Disponible uniquement avec un custom firmware (ARK-5).", "カスタムファームウェア（ARK-5）でのみ使用できます。")
X(T_AUTOSTART_ON,    "Autostart eingeschaltet", "Autostart turned on", "Inicio automático activado", "Démarrage auto activé", "自動起動をオンにしました")
X(T_AUTOSTART_OFF,   "Autostart ausgeschaltet", "Autostart turned off", "Inicio automático desactivado", "Démarrage auto désactivé", "自動起動をオフにしました")
X(T_AUTOSTART_FAIL,  "Autostart konnte nicht geändert werden", "Could not change autostart", "No se pudo cambiar el inicio automático", "Impossible de modifier le démarrage auto", "自動起動を変更できませんでした")

/* ---------------------------------------------------------------- Emulator: ROM-Auswahl und Pause-Menü */
X(T_CORE,            "Kern: %s", "Core: %s", "Núcleo: %s", "Cœur : %s", "コア：%s")
X(T_FILE_TYPES,      "Dateitypen:", "File types:", "Tipos de archivo:", "Types de fichier :", "ファイル形式：")
X(T_RESCAN,          "Neu einlesen", "Rescan", "Volver a buscar", "Actualiser", "再読み込み")
X(T_MENU_HINT,       "SELECT + START: Menü", "SELECT + START: Menu", "SELECT + START: Menú", "SELECT + START : Menu", "SELECT + START：メニュー")
X(T_DETAILS_IN_LOG,  "Details stehen in ms0:/LUMORA/lumora.log", "See ms0:/LUMORA/lumora.log for details", "Detalles en ms0:/LUMORA/lumora.log", "Détails dans ms0:/LUMORA/lumora.log", "詳細は ms0:/LUMORA/lumora.log")
X(T_RETURNING,       "Zurück zu Lumora …", "Back to Lumora …", "Volviendo a Lumora…", "Retour à Lumora…", "Lumoraに戻ります…")
X(T_RESUME,          "Fortsetzen", "Resume", "Continuar", "Reprendre", "再開")
X(T_SAVE_STATE,      "Spielstand speichern", "Save state", "Guardar partida", "Sauvegarder", "セーブ")
X(T_LOAD_STATE,      "Spielstand laden", "Load state", "Cargar partida", "Charger", "ロード")
X(T_SLOT,            "Slot", "Slot", "Ranura", "Emplacement", "スロット")
X(T_VIEW,            "Bildformat", "Display", "Imagen", "Affichage", "画面サイズ")
X(T_FILTER,          "Bildfilter", "Filter", "Filtro", "Filtre", "フィルター")
X(T_RESET,           "Neu starten", "Reset", "Reiniciar", "Redémarrer", "リセット")
X(T_BACK_TO_LUMORA,  "Zurück zu Lumora", "Back to Lumora", "Volver a Lumora", "Retour à Lumora", "Lumoraに戻る")
X(T_QUIT_GAME,       "Spiel beenden", "Quit game", "Salir del juego", "Quitter le jeu", "ゲームを終了")
X(T_VIEW_ASPECT,     "Seitenverhältnis", "Aspect ratio", "Proporción", "Proportions", "オリジナル比率")
X(T_VIEW_FULL,       "Vollbild", "Full screen", "Completa", "Plein écran", "全画面")
X(T_VIEW_ORIGINAL,   "Original (1:1)", "Original (1:1)", "Original (1:1)", "Original (1:1)", "等倍（1:1）")
X(T_SMOOTH,          "Weich", "Smooth", "Suave", "Lisse", "なめらか")
X(T_SHARP,           "Scharf", "Sharp", "Nítido", "Net", "くっきり")
X(T_SLOT_USED,       "belegt", "used", "usada", "occupé", "使用中")
X(T_SLOT_FREE,       "leer", "empty", "vacía", "vide", "空き")
X(T_SAVED_SLOT,      "Gespeichert in Slot %d", "Saved to slot %d", "Guardado en la ranura %d", "Sauvegardé (emplacement %d)", "スロット%dにセーブしました")
X(T_SAVE_FAILED,     "Speichern fehlgeschlagen (Slot %d)", "Saving failed (slot %d)", "Error al guardar (ranura %d)", "Échec de la sauvegarde (emplacement %d)", "セーブに失敗しました（スロット%d）")
X(T_STATE_LOADED,    "Spielstand geladen", "State loaded", "Partida cargada", "Sauvegarde chargée", "ロードしました")
X(T_SLOT_EMPTY,      "Slot %d ist leer", "Slot %d is empty", "La ranura %d está vacía", "L’emplacement %d est vide", "スロット%dは空です")
X(T_KEEP_PLAYING,    "Weiterspielen", "Keep playing", "Seguir jugando", "Continuer", "ゲームに戻る")
