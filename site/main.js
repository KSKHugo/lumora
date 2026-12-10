/* Lumora – Projektseite: Sprache und Scroll-Effekte. Kein Framework, keine externen Dateien. */
(function () {
  'use strict';

  /* ================================================================ Sprache */
  // Deutsch steht im HTML; hier Englisch, Spanisch, Französisch und Japanisch – jeweils mit
  // denselben Schlüsseln wie die data-i18n-Attribute. Beim Umschalten auf DE wird der
  // ursprüngliche HTML-Inhalt wiederhergestellt. Fehlt ein Schlüssel, gilt Englisch.
  var LANGS = ['de', 'en', 'es', 'fr', 'ja'];
  var NB = ' ';   // geschütztes Leerzeichen (französische Typografie vor : ; ! ? und in « »)
  var I18N = {};

  I18N.en = {
    'nav.tour': 'Tour', 'nav.systems': 'Systems', 'nav.sync': 'Sync', 'nav.tech': 'Tech', 'nav.release': 'Release',
    'hero.eyebrow': 'Version 0.9.2 · available now',
    'hero.title': 'Eleven consoles.<br><span class="grad">One PSP.</span>',
    'hero.lead': 'Lumora turns your PSP into the retro console it always wanted to be. One home screen for GBA, SNES, Mega Drive &amp; more – with box art, game info and your PSP library.',
    'hero.outroEyebrow': 'Lumora 0.9',
    'hero.outro': 'Meet your new<br><span class="grad">home screen.</span>',
    'hero.scroll': 'Scroll',
    'tour.1.t': 'Feels like a console.',
    'tour.1.d': 'A carousel of every system, soft waves in the background and “Recently played” with box art – one press of ✕ and you’re in the game.',
    'tour.2.t': 'Box art and info. Automatically.',
    'tour.2.d': 'Every game with cover, year, genre, studio and player count. Lumora Sync identifies your games by checksum and sets everything up.',
    'tour.3.t': 'More than a file name.',
    'tour.3.d': 'Press △ for the detail view: big cover, description and everything worth knowing – right on your PSP.',
    'tour.4.t': 'Your PSP games belong here too.',
    'tour.4.d': 'ISOs, CSOs, PSN titles, PS1 classics and homebrew – with icon and background art from the game itself. Launched through your custom firmware.',
    'tour.5.t': 'SELECT + START. Full control.',
    'tour.5.d': 'The pause menu sits on top of every game: ten save slots, aspect ratio, filtering, reset and back to Lumora.',
    'tour.1.alt': 'Lumora home screen with system carousel',
    'tour.2.alt': 'Game list with cover and info',
    'tour.3.alt': 'Detail view with description',
    'tour.4.alt': 'PSP games with PSP, PS1 and homebrew categories',
    'tour.5.alt': 'In-game pause menu',
    'tour.caption': 'Real captures of Lumora, upscaled 6×. The games shown are fictional demo content.',
    'more.eyebrow': 'Also on your PSP',
    'more.title': 'Your games. <span class="grad">Your way.</span>',
    'more.f1.t': 'Favorites',
    'more.f1.d': 'The first tile on the far left of the carousel gathers your favorite games from every system. Press □ in any game list to add or remove a game – shown with cover and info, just like the system lists.',
    'more.f2.t': 'Starts with your PSP',
    'more.f2.d': 'If you like, Lumora launches the moment you switch on your PSP – turn it on in settings (START on the home screen). Hold L while the PSP starts up to skip it once. Requires ARK-5 custom firmware; quitting takes you to the XMB as usual.',
    'more.f3.t': 'Five languages',
    'more.f3.d': 'English, German, Spanish, French and Japanese. Lumora follows your PSP’s system language – and you can switch anytime in settings.',
    'statement': 'No folder chaos. No cover crafting. Drop in your games – Lumora detects the system, fetches box art and info, and puts everything in the right place.',
    'sys.eyebrow': 'Systems',
    'sys.title': 'Eleven systems. <span class="grad">Nine cores.</span> One menu.',
    'sys.psp.t': 'PSP, PS1 &amp; homebrew',
    'sys.psp.d': 'ISO · CSO · PBP – with metadata',
    'sync.eyebrow': 'Lumora Sync · Mac · Windows · Linux',
    'sync.title': 'Drag. Drop. <span class="grad">Done.</span>',
    'sync.lead': 'Lumora Sync runs on your computer and takes care of the rest: sorting games, fetching box art and descriptions, installing Lumora and backing up your saves.',
    'sync.alt': 'Lumora Sync: systems, cover status and sync button',
    'sync.f1.t': 'Knows every game', 'sync.f1.d': 'CRC32 checksums against libretro’s No-Intro databases – no matter what the file is called.',
    'sync.f2.t': 'Box art &amp; descriptions', 'sync.f2.d': 'Covers from libretro-thumbnails, resized for the PSP. Descriptions from Wikipedia, in English or German – plus a search file so your PSP can search the descriptions too.',
    'sync.f3.t': 'Drag &amp; drop', 'sync.f3.d': 'Drop files, folders or ZIPs. Systems, duplicates, BIOS files and PSP ISOs are sorted automatically.',
    'sync.f4.t': 'Stays with you', 'sync.f4.d': 'Runs locally and needs nothing but Python 3 – no install, no account, no game downloads. “Report a problem” sends only anonymized logs, and only if you want.',
    'tech.eyebrow': 'For techies',
    'tech.title': 'Under the hood.',
    'tech.lead': 'A lean C shell around proven libretro cores – built for 333 MHz and 32 MB of RAM.',
    'tech.s1': 'libretro cores, statically linked', 'tech.s2': 'systems in one menu', 'tech.s3': 'for the complete package', 'tech.s4': 'dependencies for Lumora Sync',
    'tech.c1.t': 'Architecture',
    'tech.c1.d': 'One EBOOT per system, each with its own core. The home screen jumps in via <code>LoadExec</code>, and the game returns exactly where you left off.',
    'tech.c2.t': 'Graphics',
    'tech.c2.d': 'sceGu with an 8888 framebuffer and custom font atlases (Inter as T8 + CLUT). The game picture goes straight to the graphics chip in the PSP’s native color format and is drawn while the core already computes the next frame.',
    'tech.c3.t': 'Audio',
    'tech.c3.d': 'Resampling to 44.1 kHz, matched to the PSP screen’s 59.94 Hz refresh, plus dynamic rate control (±0.5 %): no crackling, no audio drifting away from the picture.',
    'tech.c4.t': 'Launcher',
    'tech.c4.d': 'Reads ISO 9660, CSO and PBP directly – PARAM.SFO, ICON0 and PIC1 included – and boots PSP and PS1 games via the matching custom firmware apitypes.',
    'tech.term1': '# source with all cores',
    'tech.term2': '# build with the pspdev toolchain',
    'tech.credits': 'Lumora stands on the shoulders of',
    'rel.eyebrow': 'First public release',
    'rel.title': 'Lumora 0.9.<br><span class="grad">Get it now.</span>',
    'rel.lead': 'One ZIP with everything: Lumora for the PSP, Lumora Sync for your computer and a manual in five languages. Unzip, copy to the Memory Stick, play.',
    'rel.cta1': 'Download Lumora 0.9.2 (7.8 MB)', 'rel.cta2': 'What’s new &amp; source code',
    'rel.box.t': 'In the box',
    'rel.box.d': '<li>Lumora for PSP (home screen + 9 cores)</li><li>Lumora Sync for Mac, Windows and Linux</li><li>Manual, licenses and full source code</li>',
    'rel.req.t': 'Requirements',
    'rel.req.d': '<li>Any PSP: 1000, 2000, 3000, Go, Street</li><li>Custom firmware, ARK-5 recommended – without it the PSP runs no homebrew</li><li>Your own games – Lumora includes none</li>',
    'rel.faq.t': 'Good to know',
    'rel.faq.d': '<li>Free and open source (MIT, cores under their own licenses)</li><li>On-device interface: English, German, Spanish, French and Japanese</li><li>No commercial redistribution (SNES and Sega core licenses)</li>',
    'foot.legal': 'Lumora is an independent fan project. PlayStation, PSP, Nintendo, Game Boy, SNES, SEGA, Mega Drive, Neo Geo, PC Engine, WonderSwan and Atari Lynx are trademarks of their respective owners. Lumora is not affiliated with any of these companies and includes no games, BIOS or firmware.',
    'foot.license': 'License', 'foot.build': 'Build it yourself',
    'nav.support': 'Donate',
    'tour.blades.t': 'Prefer blades?',
    'tour.blades.d': 'One setting turns the carousel into the blade view: every system gets its own blade with game list and cover. L/R flips through them with a short swoosh, and “Recently played” stays one press away at the bottom.',
    'tour.blades.alt': 'Blade view: every system on its own blade with game list and cover',
    'tour.search.t': 'Find, don’t hunt.',
    'tour.search.d': 'Search covers every system and looks beyond names – into genre, studio and description. Search for a genre and you’ll find every matching game, even when its name gives nothing away.',
    'tour.search.alt': 'Search across all systems: “RACING” finds racing games by genre and description',
    'more.f4.t': 'Swoosh sound',
    'more.f4.d': 'Switching systems plays a short swoosh in the direction you move – made just for Lumora, in both views. Prefer silence? Turn it off under “Sounds” in settings.',
    'more.f5.t': 'Search everything',
    'more.f5.d': 'One search field for every system, including your PSP and PS1 games. It looks through names, titles, genres, studios and descriptions; name matches come first. Lumora Sync provides the texts.',
    'more.f6.t': 'More speed on the PSP',
    'more.f6.d': 'The graphics chip draws the picture while the CPU is already working on the next one. European 50 Hz games run at the right speed, the Neo Geo Pocket core needs about a third less CPU time, and audio follows the screen’s refresh rate.',
    'don.eyebrow': 'Support',
    'don.title': 'Enjoying Lumora?',
    'don.lead': 'Lumora is free and will stay that way. If you’d like to support its development, a donation is very welcome – every amount helps fund new features and testing on real hardware.',
    'don.cta': 'Donate with PayPal',
    'don.note': 'Voluntary, with nothing in return. Lumora stays open source – with or without a donation.',
    'foot.donate': 'Donate', 'foot.imprint': 'Legal notice', 'foot.privacy': 'Privacy'
  };

  I18N.es = {
    'nav.tour': 'Recorrido', 'nav.systems': 'Sistemas', 'nav.sync': 'Sync', 'nav.tech': 'Tecnología', 'nav.release': 'Lanzamiento',
    'hero.eyebrow': 'Versión 0.9.2 · ya disponible',
    'hero.title': 'Once consolas.<br><span class="grad">Una PSP.</span>',
    'hero.lead': 'Lumora convierte tu PSP en la consola retro que siempre quiso ser. Un menú de inicio para GBA, SNES, Mega Drive y compañía, con carátulas, información y tus juegos de PSP.',
    'hero.outroEyebrow': 'Lumora 0.9',
    'hero.outro': 'Este es tu nuevo<br><span class="grad">menú de inicio.</span>',
    'hero.scroll': 'Desliza',
    'tour.1.t': 'Se siente como una consola.',
    'tour.1.d': 'Un carrusel con todos los sistemas, ondas suaves de fondo y «Jugado recientemente» con carátula: pulsa ✕ y ya estás jugando.',
    'tour.2.t': 'Carátulas e info. Sin mover un dedo.',
    'tour.2.d': 'Cada juego con carátula, año, género, estudio y número de jugadores. Lumora Sync reconoce tus juegos por su suma de verificación y lo prepara todo.',
    'tour.3.t': 'Más que un nombre de archivo.',
    'tour.3.d': 'Pulsa △ para abrir la vista de detalle: carátula grande, descripción y todo lo que hay que saber, directamente en tu PSP.',
    'tour.4.t': 'Tus juegos de PSP también tienen sitio.',
    'tour.4.d': 'ISO, CSO, títulos de PSN, clásicos de PS1 y homebrew, con el icono y la imagen de fondo del propio juego. Se inician a través de tu custom firmware.',
    'tour.5.t': 'SELECT + START. Todo bajo control.',
    'tour.5.d': 'El menú de pausa está siempre a mano en cada juego: diez ranuras de guardado, formato de imagen, filtros, reinicio y vuelta a Lumora.',
    'tour.1.alt': 'Pantalla de inicio de Lumora con el carrusel de sistemas',
    'tour.2.alt': 'Lista de juegos con carátula e información',
    'tour.3.alt': 'Vista de detalle con descripción',
    'tour.4.alt': 'Juegos de PSP con las categorías PSP, PS1 y homebrew',
    'tour.5.alt': 'Menú de pausa durante el juego',
    'tour.caption': 'Capturas reales de Lumora, ampliadas 6×. Los juegos que aparecen son contenido de demostración ficticio.',
    'more.eyebrow': 'Además, en tu PSP',
    'more.title': 'Tus juegos. <span class="grad">A tu manera.</span>',
    'more.f1.t': 'Favoritos',
    'more.f1.d': 'La primera tarjeta, a la izquierda del todo en el carrusel, reúne tus juegos favoritos de todos los sistemas. Pulsa □ en cualquier lista para añadir o quitar un juego. Se muestran con carátula e información, igual que las listas de cada sistema.',
    'more.f2.t': 'Arranca con tu PSP',
    'more.f2.d': 'Si quieres, Lumora se inicia nada más encender la PSP: actívalo en los ajustes (START en la pantalla de inicio). Mantén pulsado L durante el arranque para saltártelo una vez. Requiere el custom firmware ARK-5; al salir de Lumora vuelves al XMB, como siempre.',
    'more.f3.t': 'Cinco idiomas',
    'more.f3.d': 'Español, inglés, alemán, francés y japonés. Lumora usa el idioma del sistema de tu PSP, y puedes cambiarlo cuando quieras en los ajustes.',
    'statement': 'Sin caos de carpetas. Sin buscar carátulas a mano. Arrastra tus juegos: Lumora detecta el sistema, descarga carátulas e información y lo coloca todo en su sitio.',
    'sys.eyebrow': 'Sistemas',
    'sys.title': 'Once sistemas. <span class="grad">Nueve núcleos.</span> Un menú.',
    'sys.psp.t': 'PSP, PS1 y homebrew',
    'sys.psp.d': 'ISO · CSO · PBP, con metadatos',
    'sync.eyebrow': 'Lumora Sync · Mac · Windows · Linux',
    'sync.title': 'Arrastra. Suelta. <span class="grad">Listo.</span>',
    'sync.lead': 'Lumora Sync se ejecuta en tu ordenador y se encarga del resto: ordena los juegos, descarga carátulas y descripciones, instala Lumora y hace copias de seguridad de tus partidas.',
    'sync.alt': 'Lumora Sync: sistemas, estado de las carátulas y botón de sincronizar',
    'sync.f1.t': 'Reconoce cada juego', 'sync.f1.d': 'Sumas CRC32 comparadas con las bases de datos No-Intro de libretro, se llame como se llame el archivo.',
    'sync.f2.t': 'Carátulas y descripciones', 'sync.f2.d': 'Carátulas de libretro-thumbnails, redimensionadas para la PSP. Textos de Wikipedia, en alemán o inglés, y además un archivo de búsqueda para que la PSP también busque en las descripciones.',
    'sync.f3.t': 'Arrastrar y soltar', 'sync.f3.d': 'Suelta archivos, carpetas o ZIP. Sistemas, duplicados, archivos de BIOS e ISO de PSP se clasifican solos.',
    'sync.f4.t': 'Todo queda en casa', 'sync.f4.d': 'Funciona en local y solo necesita Python 3: sin instalación, sin cuenta y sin descargas de juegos. Si informas de un problema, solo se envían registros anonimizados, y solo si tú quieres.',
    'tech.eyebrow': 'Para los más técnicos',
    'tech.title': 'Bajo el capó.',
    'tech.lead': 'Una capa ligera en C alrededor de núcleos libretro de probada eficacia, pensada para 333 MHz y 32 MB de RAM.',
    'tech.s1': 'núcleos libretro, enlazados estáticamente', 'tech.s2': 'sistemas en un solo menú', 'tech.s3': 'el paquete completo', 'tech.s4': 'dependencias para Lumora Sync',
    'tech.c1.t': 'Arquitectura',
    'tech.c1.d': 'Un EBOOT por sistema, cada uno con su propio núcleo. La pantalla de inicio salta a él con <code>LoadExec</code>, y al salir del juego vuelves justo donde estabas.',
    'tech.c2.t': 'Gráficos',
    'tech.c2.d': 'sceGu con framebuffer 8888 y atlas de fuentes propios (Inter como T8 + CLUT). La imagen del juego llega al chip gráfico directamente en el formato de color de la PSP y se dibuja mientras el núcleo ya calcula el siguiente fotograma.',
    'tech.c3.t': 'Audio',
    'tech.c3.d': 'Remuestreo a 44,1 kHz, ajustado a los 59,94 Hz de la pantalla de la PSP, con ajuste dinámico de frecuencia (±0,5 %): sin chasquidos y sin desfase entre imagen y sonido.',
    'tech.c4.t': 'Lanzador',
    'tech.c4.d': 'Lee ISO 9660, CSO y PBP directamente, incluidos PARAM.SFO, ICON0 y PIC1, e inicia juegos de PSP y PS1 con los apitypes adecuados del custom firmware.',
    'tech.term1': '# código fuente con todos los núcleos',
    'tech.term2': '# compilar con la toolchain de pspdev',
    'tech.credits': 'Lumora se apoya en los hombros de',
    'rel.eyebrow': 'Primera versión pública',
    'rel.title': 'Lumora 0.9.<br><span class="grad">Ya disponible.</span>',
    'rel.lead': 'Un ZIP con todo: Lumora para la PSP, Lumora Sync para tu ordenador y un manual en cinco idiomas. Descomprime, copia a la Memory Stick y a jugar.',
    'rel.cta1': 'Descargar Lumora 0.9.2 (7,8 MB)', 'rel.cta2': 'Novedades y código fuente',
    'rel.box.t': 'Qué incluye',
    'rel.box.d': '<li>Lumora para PSP (pantalla de inicio + 9 núcleos)</li><li>Lumora Sync para Mac, Windows y Linux</li><li>Manual, licencias y código fuente completo</li>',
    'rel.req.t': 'Requisitos',
    'rel.req.d': '<li>Cualquier PSP: 1000, 2000, 3000, Go, Street</li><li>Custom firmware, se recomienda ARK-5: sin él, la PSP no ejecuta homebrew</li><li>Tus propios juegos: Lumora no incluye ninguno</li>',
    'rel.faq.t': 'Conviene saber',
    'rel.faq.d': '<li>Gratis y de código abierto (MIT; los núcleos, con sus propias licencias)</li><li>Interfaz en la PSP: español, inglés, alemán, francés y japonés</li><li>No se permite la distribución comercial (licencias de los núcleos de SNES y Sega)</li>',
    'foot.legal': 'Lumora es un proyecto independiente hecho por fans. PlayStation, PSP, Nintendo, Game Boy, SNES, SEGA, Mega Drive, Neo Geo, PC Engine, WonderSwan y Atari Lynx son marcas de sus respectivos propietarios. Lumora no está vinculado a ninguna de estas empresas y no incluye juegos, BIOS ni firmware.',
    'foot.license': 'Licencia', 'foot.build': 'Compílalo tú mismo',
    'nav.support': 'Donar',
    'tour.blades.t': '¿Prefieres las blades?',
    'tour.blades.d': 'Con un ajuste, el carrusel se convierte en la vista de blades: cada sistema tiene su propia hoja con lista de juegos y carátula. L/R pasa de una a otra con un breve sonido de barrido, y «Jugados recientemente» sigue a un botón de distancia, abajo.',
    'tour.blades.alt': 'Vista de blades: cada sistema en su propia hoja con lista de juegos y carátula',
    'tour.search.t': 'Encontrar sin rebuscar.',
    'tour.search.d': 'La búsqueda abarca todos los sistemas y no solo mira los nombres: también el género, el estudio y la descripción. Busca un género y aparecerán todos los juegos que encajen, aunque el nombre no lo diga.',
    'tour.search.alt': 'Búsqueda en todos los sistemas: «RACING» encuentra juegos de carreras por género y descripción',
    'more.f4.t': 'Sonido de barrido',
    'more.f4.d': 'Al cambiar de sistema suena un breve barrido en la dirección del movimiento, creado expresamente para Lumora y presente en ambas vistas. ¿Prefieres silencio? Desactívalo en los ajustes, en «Sonidos».',
    'more.f5.t': 'Búsqueda total',
    'more.f5.d': 'Un solo campo de búsqueda para todos los sistemas, incluidos tus juegos de PSP y PS1. Busca en nombres, títulos, géneros, estudios y descripciones; las coincidencias en el nombre aparecen primero. Los textos los prepara Lumora Sync.',
    'more.f6.t': 'Más rápido en la PSP',
    'more.f6.d': 'El chip gráfico dibuja la imagen mientras el procesador ya calcula la siguiente. Los juegos europeos de 50 Hz van a la velocidad correcta, el núcleo de Neo Geo Pocket necesita casi un tercio menos de tiempo de CPU y el sonido sigue la frecuencia de la pantalla.',
    'don.eyebrow': 'Apoyar',
    'don.title': '¿Te gusta Lumora?',
    'don.lead': 'Lumora es gratis y lo seguirá siendo. Si quieres apoyar su desarrollo, te agradeceré mucho una donación: cualquier cantidad ayuda a financiar nuevas funciones y pruebas en hardware real.',
    'don.cta': 'Donar con PayPal',
    'don.note': 'Voluntario y sin contraprestación. Lumora sigue siendo de código abierto, con o sin donación.',
    'foot.donate': 'Donar', 'foot.imprint': 'Aviso legal', 'foot.privacy': 'Privacidad'
  };

  I18N.fr = {
    'nav.tour': 'Visite', 'nav.systems': 'Systèmes', 'nav.sync': 'Sync', 'nav.tech': 'Technique', 'nav.release': 'Sortie',
    'hero.eyebrow': 'Version 0.9.2 · disponible',
    'hero.title': 'Onze consoles.<br><span class="grad">Une PSP.</span>',
    'hero.lead': 'Lumora fait de votre PSP la console rétro qu’elle a toujours rêvé d’être. Un seul écran d’accueil pour GBA, SNES, Mega Drive et bien d’autres, avec jaquettes, fiches de jeu et vos jeux PSP.',
    'hero.outroEyebrow': 'Lumora 0.9',
    'hero.outro': 'Voici votre nouvel<br><span class="grad">écran d’accueil.</span>',
    'hero.scroll': 'Défiler',
    'tour.1.t': 'Comme une vraie console.',
    'tour.1.d': 'Un carrousel de tous les systèmes, de douces vagues en arrière-plan et «' + NB + 'Joués récemment' + NB + '» avec jaquette' + NB + ': une pression sur ✕ et vous voilà en jeu.',
    'tour.2.t': 'Jaquettes et infos. Automatiquement.',
    'tour.2.d': 'Chaque jeu avec sa jaquette, son année, son genre, son studio et son nombre de joueurs. Lumora Sync identifie vos jeux par somme de contrôle et s’occupe de tout.',
    'tour.3.t': 'Bien plus qu’un nom de fichier.',
    'tour.3.d': 'Appuyez sur △ pour la vue détaillée' + NB + ': grande jaquette, description et tout ce qu’il faut savoir, directement sur votre PSP.',
    'tour.4.t': 'Vos jeux PSP ont aussi leur place.',
    'tour.4.d': 'ISO, CSO, titres PSN, classiques PS1 et homebrew, avec l’icône et l’image de fond du jeu lui-même. Lancés via votre custom firmware.',
    'tour.5.t': 'SELECT + START. Tout sous contrôle.',
    'tour.5.d': 'Le menu pause s’affiche par-dessus chaque jeu' + NB + ': dix emplacements de sauvegarde, format d’image, filtres, redémarrage et retour à Lumora.',
    'tour.1.alt': 'Écran d’accueil de Lumora avec le carrousel des systèmes',
    'tour.2.alt': 'Liste de jeux avec jaquettes et infos',
    'tour.3.alt': 'Vue détaillée avec description',
    'tour.4.alt': 'Jeux PSP avec les catégories PSP, PS1 et homebrew',
    'tour.5.alt': 'Menu pause en jeu',
    'tour.caption': 'Captures réelles de Lumora, agrandies 6×. Les jeux présentés sont des contenus de démonstration fictifs.',
    'more.eyebrow': 'Aussi sur votre PSP',
    'more.title': 'Vos jeux. <span class="grad">À votre façon.</span>',
    'more.f1.t': 'Favoris',
    'more.f1.d': 'La première vignette, tout à gauche du carrousel, réunit vos jeux préférés de tous les systèmes. Dans n’importe quelle liste, □ ajoute ou retire un jeu. Ils s’affichent avec jaquette et infos, comme dans les listes de chaque système.',
    'more.f2.t': 'Démarre avec votre PSP',
    'more.f2.d': 'Si vous le souhaitez, Lumora se lance dès que vous allumez la PSP. Activez-le dans les réglages (START sur l’écran d’accueil). Maintenez L pendant le démarrage pour l’ignorer une fois. Nécessite le custom firmware ARK-5' + NB + '; quitter Lumora vous ramène au XMB, comme d’habitude.',
    'more.f3.t': 'Cinq langues',
    'more.f3.d': 'Français, anglais, allemand, espagnol et japonais. Lumora suit la langue système de votre PSP, et vous pouvez en changer à tout moment dans les réglages.',
    'statement': 'Fini le chaos de dossiers. Fini le bricolage de jaquettes. Glissez vos jeux' + NB + ': Lumora reconnaît le système, récupère jaquettes et infos, et range tout au bon endroit.',
    'sys.eyebrow': 'Systèmes',
    'sys.title': 'Onze systèmes. <span class="grad">Neuf cœurs.</span> Un menu.',
    'sys.psp.t': 'PSP, PS1 et homebrew',
    'sys.psp.d': 'ISO · CSO · PBP, avec métadonnées',
    'sync.eyebrow': 'Lumora Sync · Mac · Windows · Linux',
    'sync.title': 'Glissez. <span class="grad">C’est fait.</span>',
    'sync.lead': 'Lumora Sync tourne sur votre ordinateur et s’occupe du reste' + NB + ': trier les jeux, récupérer jaquettes et descriptions, installer Lumora et sauvegarder vos parties.',
    'sync.alt': 'Lumora Sync' + NB + ': systèmes, état des jaquettes et bouton de synchronisation',
    'sync.f1.t': 'Reconnaît chaque jeu', 'sync.f1.d': 'Sommes de contrôle CRC32 comparées aux bases No-Intro de libretro, quel que soit le nom du fichier.',
    'sync.f2.t': 'Jaquettes et descriptions', 'sync.f2.d': 'Jaquettes issues de libretro-thumbnails, redimensionnées pour la PSP. Textes tirés de Wikipédia, en allemand ou en anglais – plus un fichier de recherche pour que la PSP cherche aussi dans les descriptions.',
    'sync.f3.t': 'Glisser-déposer', 'sync.f3.d': 'Déposez fichiers, dossiers ou ZIP. Systèmes, doublons, fichiers BIOS et ISO PSP sont triés automatiquement.',
    'sync.f4.t': 'Tout reste chez vous', 'sync.f4.d': 'Fonctionne en local et ne demande que Python 3' + NB + ': aucune installation, aucun compte, aucun téléchargement de jeux. Signaler un problème n’envoie que des journaux anonymisés, et seulement si vous le voulez.',
    'tech.eyebrow': 'Côté technique',
    'tech.title': 'Sous le capot.',
    'tech.lead': 'Une enveloppe en C légère autour de cœurs libretro éprouvés, conçue pour 333' + NB + 'MHz et 32' + NB + 'Mo de RAM.',
    'tech.s1': 'cœurs libretro, liés statiquement', 'tech.s2': 'systèmes dans un seul menu', 'tech.s3': 'pour le paquet complet', 'tech.s4': 'dépendance pour Lumora Sync',
    'tech.c1.t': 'Architecture',
    'tech.c1.d': 'Un EBOOT par système, chacun avec son propre cœur. L’écran d’accueil y bascule via <code>LoadExec</code>, et le jeu vous ramène exactement là où vous étiez.',
    'tech.c2.t': 'Graphismes',
    'tech.c2.d': 'sceGu avec un framebuffer 8888 et des atlas de polices maison (Inter en T8 + CLUT). L’image du jeu arrive directement à la puce graphique dans le format de couleur de la PSP et s’affiche pendant que le cœur calcule déjà l’image suivante.',
    'tech.c3.t': 'Audio',
    'tech.c3.d': 'Rééchantillonnage à 44,1' + NB + 'kHz, calé sur les 59,94' + NB + 'Hz de l’écran de la PSP, avec ajustement dynamique du débit (±0,5' + NB + '%)' + NB + ': ni craquements, ni décalage entre l’image et le son.',
    'tech.c4.t': 'Lanceur',
    'tech.c4.d': 'Lit directement ISO 9660, CSO et PBP (PARAM.SFO, ICON0 et PIC1 compris) et lance les jeux PSP et PS1 via les apitypes adaptés du custom firmware.',
    'tech.term1': '# sources avec tous les cœurs',
    'tech.term2': '# compilation avec la toolchain pspdev',
    'tech.credits': 'Lumora repose sur les épaules de',
    'rel.eyebrow': 'Première version publique',
    'rel.title': 'Lumora 0.9.<br><span class="grad">Disponible.</span>',
    'rel.lead': 'Un ZIP avec tout' + NB + ': Lumora pour la PSP, Lumora Sync pour votre ordinateur et un mode d’emploi en cinq langues. Décompressez, copiez sur le Memory Stick, jouez.',
    'rel.cta1': 'Télécharger Lumora 0.9.2 (7,8' + NB + 'Mo)', 'rel.cta2': 'Nouveautés et code source',
    'rel.box.t': 'Contenu',
    'rel.box.d': '<li>Lumora pour PSP (écran d’accueil + 9 cœurs)</li><li>Lumora Sync pour Mac, Windows et Linux</li><li>Mode d’emploi, licences et code source complet</li>',
    'rel.req.t': 'Configuration requise',
    'rel.req.d': '<li>N’importe quelle PSP' + NB + ': 1000, 2000, 3000, Go, Street</li><li>Custom firmware, ARK-5 recommandé' + NB + ': sans lui, la PSP ne lance aucun homebrew</li><li>Vos propres jeux' + NB + ': Lumora n’en contient aucun</li>',
    'rel.faq.t': 'Bon à savoir',
    'rel.faq.d': '<li>Gratuit et open source (MIT, cœurs sous leurs propres licences)</li><li>Interface sur la PSP' + NB + ': français, anglais, allemand, espagnol et japonais</li><li>Pas de redistribution commerciale (licences des cœurs SNES et Sega)</li>',
    'foot.legal': 'Lumora est un projet de fan indépendant. PlayStation, PSP, Nintendo, Game Boy, SNES, SEGA, Mega Drive, Neo Geo, PC Engine, WonderSwan et Atari Lynx sont des marques de leurs propriétaires respectifs. Lumora n’est affilié à aucune de ces entreprises et ne contient aucun jeu, BIOS ou firmware.',
    'foot.license': 'Licence', 'foot.build': 'Compiler soi-même',
    'nav.support': 'Faire un don',
    'tour.blades.t': 'Plutôt des blades' + NB + '?',
    'tour.blades.d': 'Un réglage transforme le carrousel en vue blades' + NB + ': chaque système a son propre volet, avec liste de jeux et jaquette. L/R les fait défiler avec un bref son de glissement, et «' + NB + 'Joués récemment' + NB + '» reste accessible d’une pression, en bas.',
    'tour.blades.alt': 'Vue blades' + NB + ': chaque système sur son propre volet, avec liste de jeux et jaquette',
    'tour.search.t': 'Trouver sans chercher.',
    'tour.search.d': 'La recherche couvre tous les systèmes et ne regarde pas que les noms' + NB + ': genre, studio et description en font partie. Cherchez un genre et vous trouverez tous les jeux qui vont avec, même si leur nom ne le dit pas.',
    'tour.search.alt': 'Recherche sur tous les systèmes' + NB + ': «' + NB + 'RACING' + NB + '» trouve les jeux de course par genre et description',
    'more.f4.t': 'Son de glissement',
    'more.f4.d': 'Quand vous changez de système, un bref son glisse dans le sens du mouvement – créé spécialement pour Lumora, dans les deux vues. Vous préférez le silence' + NB + '? Désactivez-le dans les réglages, sous «' + NB + 'Sons' + NB + '».',
    'more.f5.t': 'Tout chercher',
    'more.f5.d': 'Un seul champ de recherche pour tous les systèmes, y compris vos jeux PSP et PS1. Il fouille les noms, titres, genres, studios et descriptions' + NB + '; les correspondances dans le nom passent en premier. Lumora Sync fournit les textes.',
    'more.f6.t': 'Plus rapide sur PSP',
    'more.f6.d': 'La puce graphique dessine l’image pendant que le processeur calcule déjà la suivante. Les jeux européens en 50' + NB + 'Hz tournent à la bonne vitesse, le cœur Neo Geo Pocket demande environ un tiers de temps processeur en moins, et le son suit la fréquence de l’écran.',
    'don.eyebrow': 'Soutenir',
    'don.title': 'Lumora vous plaît' + NB + '?',
    'don.lead': 'Lumora est gratuit et le restera. Si vous souhaitez soutenir son développement, un don me fera très plaisir' + NB + ': chaque montant aide à financer de nouvelles fonctions et des tests sur du vrai matériel.',
    'don.cta': 'Faire un don avec PayPal',
    'don.note': 'Facultatif et sans contrepartie. Lumora reste open source, avec ou sans don.',
    'foot.donate': 'Faire un don', 'foot.imprint': 'Mentions légales', 'foot.privacy': 'Confidentialité'
  };

  I18N.ja = {
    'nav.tour': 'ツアー', 'nav.systems': 'システム', 'nav.sync': 'Sync', 'nav.tech': 'テクノロジー', 'nav.release': 'リリース',
    'hero.eyebrow': 'バージョン0.9.2・公開中',
    'hero.title': '11のゲーム機を、<br><span class="grad">1台のPSPに。</span>',
    'hero.lead': 'Lumoraは、PSPをずっとなりたかったレトロゲーム機に変えます。GBA、SNES、Mega Driveなどをひとつのホーム画面に。カバーアートやゲーム情報、PSPのゲームもいっしょに並びます。',
    'hero.outroEyebrow': 'Lumora 0.9',
    'hero.outro': 'これが、新しい<br><span class="grad">ホーム画面。</span>',
    'hero.scroll': 'スクロール',
    'tour.1.t': 'まるで、ゲーム機。',
    'tour.1.d': 'すべてのシステムが並ぶカルーセルに、背景のやわらかな波。「最近プレイしたゲーム」はカバー付きで、ボタンひとつですぐにプレイできます。',
    'tour.2.t': 'カバーも情報も。自動で。',
    'tour.2.d': 'どのゲームにも、カバー、発売年、ジャンル、開発元、プレイ人数。Lumora Syncがチェックサムでゲームを識別し、すべてを整えます。',
    'tour.3.t': 'ファイル名だけじゃない。',
    'tour.3.d': '△で詳細画面へ。大きなカバー、紹介文、知っておきたい情報のすべてを、PSPの上で。',
    'tour.4.t': 'PSPのゲームも、ここに。',
    'tour.4.d': 'ISO、CSO、PSNタイトル、PS1の名作、そしてHomebrew。アイコンも背景画像もゲーム本体から読み込みます。起動はお使いのカスタムファームウェア経由で。',
    'tour.5.t': 'SELECT + START。すべて思いのまま。',
    'tour.5.d': 'ポーズメニューはどのゲーム中でも呼び出せます。10個のセーブスロット、画面比率、フィルター、リセット、そしてLumoraへの復帰。',
    'tour.1.alt': 'システムのカルーセルが並ぶLumoraのホーム画面',
    'tour.2.alt': 'カバーと情報付きのゲームリスト',
    'tour.3.alt': '紹介文付きの詳細画面',
    'tour.4.alt': 'PSP、PS1、Homebrewのカテゴリーに分かれたPSPのゲーム',
    'tour.5.alt': 'ゲーム中のポーズメニュー',
    'tour.caption': 'Lumoraの実際の画面を6倍にアップスケールしています。登場するゲームは架空のデモ用コンテンツです。',
    'more.eyebrow': 'PSPで、もっと快適に',
    'more.title': '好きなゲームを、<br><span class="grad">好きなように。</span>',
    'more.f1.t': 'お気に入り',
    'more.f1.d': 'カルーセルのいちばん左のタイルに、全システムのお気に入りをまとめました。どのゲームリストでも□を押せば追加・削除できます。表示はシステム別のリストと同じく、カバーと情報付き。',
    'more.f2.t': 'PSPと同時に起動',
    'more.f2.d': 'お好みで、PSPの電源を入れるとすぐにLumoraが起動するように設定できます。ホーム画面でSTARTを押して設定からオンに。起動中にLを押し続ければ、一度だけスキップできます。ARK-5カスタムファームウェアが必要です。Lumoraを終了すると、いつもどおりXMBに戻ります。',
    'more.f3.t': '5つの言語',
    'more.f3.d': '日本語、英語、ドイツ語、スペイン語、フランス語に対応。PSPのシステム言語に自動で合わせ、設定からいつでも切り替えられます。',
    'statement': 'フォルダの整理も、カバー集めも、もういりません。ゲームを入れるだけで、Lumoraがシステムを判別し、カバーと情報を取得して、すべてを正しい場所に置きます。',
    'sys.eyebrow': 'システム',
    'sys.title': '11のシステム。<span class="grad">9つのコア。</span>ひとつのメニュー。',
    'sys.psp.t': 'PSP、PS1、Homebrew',
    'sys.psp.d': 'ISO · CSO · PBP（メタデータ付き）',
    'sync.eyebrow': 'Lumora Sync · Mac · Windows · Linux',
    'sync.title': '入れるだけ。<span class="grad">完了。</span>',
    'sync.lead': 'Lumora Syncはパソコン上で動き、あとのことをすべて引き受けます。ゲームの仕分け、カバーと紹介文の取得、Lumoraのインストール、セーブデータのバックアップまで。',
    'sync.alt': 'Lumora Sync：システム、カバーの取得状況、同期ボタン',
    'sync.f1.t': 'どんなゲームも識別', 'sync.f1.d': 'CRC32チェックサムをlibretroのNo-Introデータベースと照合。ファイル名が何であっても見分けます。',
    'sync.f2.t': 'カバーと紹介文', 'sync.f2.d': 'カバーはlibretro-thumbnailsから取得し、PSP向けに縮小。紹介文はWikipediaから、ドイツ語または英語で。さらに検索用ファイルを作るので、PSPで紹介文も検索できます。',
    'sync.f3.t': 'ドラッグ＆ドロップ', 'sync.f3.d': 'ファイル、フォルダ、ZIPをドロップするだけ。システム、重複、BIOSファイル、PSPのISOも自動で振り分けます。',
    'sync.f4.t': 'すべて手元で', 'sync.f4.d': 'ローカルだけで動作し、必要なのはPython 3のみ。インストールもアカウントも不要で、ゲームのダウンロードも一切ありません。問題を報告するときに送られるのは匿名化したログだけで、送るかどうかはあなたが決めます。',
    'tech.eyebrow': 'テック好きのあなたへ',
    'tech.title': '中身を、のぞいてみる。',
    'tech.lead': '実績あるlibretroコアを、軽量なCのシェルで包みました。333 MHzと32 MBのRAMのために設計しています。',
    'tech.s1': '静的リンクされたlibretroコア', 'tech.s2': 'ひとつのメニューに並ぶシステム', 'tech.s3': 'パッケージ全体のサイズ', 'tech.s4': 'Lumora Syncに必要な依存関係',
    'tech.c1.t': 'アーキテクチャ',
    'tech.c1.d': 'システムごとにEBOOTがあり、それぞれが専用のコアを搭載。ホーム画面から<code>LoadExec</code>でジャンプし、ゲームを終えると元いた場所にそのまま戻ります。',
    'tech.c2.t': 'グラフィックス',
    'tech.c2.d': '8888フレームバッファのsceGuと独自のフォントアトラス（InterをT8 + CLUTで）。ゲーム画面はPSPのカラー形式のままグラフィックチップへ送られ、コアが次のフレームを計算している間に描画されます。',
    'tech.c3.t': 'オーディオ',
    'tech.c3.d': 'PSP画面の59.94 Hzに合わせて44.1 kHzにリサンプリングし、さらに動的レート制御（±0.5%）。プチノイズも、映像と音のずれもありません。',
    'tech.c4.t': 'ランチャー',
    'tech.c4.d': 'ISO 9660、CSO、PBPを直接読み込み、PARAM.SFO、ICON0、PIC1にも対応。PSPとPS1のゲームは、カスタムファームウェアの適切なapitypeで起動します。',
    'tech.term1': '# すべてのコアを含むソースコード',
    'tech.term2': '# pspdevツールチェーンでビルド',
    'tech.credits': 'Lumoraを支えるプロジェクト',
    'rel.eyebrow': '最初の公開版',
    'rel.title': 'Lumora 0.9。<br><span class="grad">いますぐ入手。</span>',
    'rel.lead': 'PSP用Lumora、パソコン用Lumora Sync、5か国語の説明書をひとつのZIPに。解凍してメモリースティックにコピーするだけです。',
    'rel.cta1': 'Lumora 0.9.2をダウンロード（7.8 MB）', 'rel.cta2': '新機能とソースコード',
    'rel.box.t': 'パッケージ内容',
    'rel.box.d': '<li>PSP用Lumora（ホーム画面＋9つのコア）</li><li>Mac、Windows、Linux用Lumora Sync</li><li>説明書、ライセンス、完全なソースコード</li>',
    'rel.req.t': '動作環境',
    'rel.req.d': '<li>すべてのPSP：1000、2000、3000、Go、Street</li><li>カスタムファームウェア（ARK-5推奨）。これがないとPSPでHomebrewを起動できません</li><li>ゲームはご自身でご用意ください。Lumoraには含まれていません</li>',
    'rel.faq.t': '知っておきたいこと',
    'rel.faq.d': '<li>無料のオープンソース（MIT。各コアはそれぞれのライセンス）</li><li>PSP上の表示言語：日本語、英語、ドイツ語、スペイン語、フランス語</li><li>商用での再配布は不可（SNESコアとSegaコアのライセンスによる）</li>',
    'foot.legal': 'Lumoraは独立したファンプロジェクトです。PlayStation、PSP、Nintendo、Game Boy、SNES、SEGA、Mega Drive、Neo Geo、PC Engine、WonderSwan、Atari Lynxは、それぞれの権利者の商標です。Lumoraはこれらの企業と一切関係がなく、ゲーム、BIOS、ファームウェアは含まれていません。',
    'foot.license': 'ライセンス', 'foot.build': '自分でビルドする',
    'nav.support': '寄付',
    'tour.blades.t': 'ブレード表示もどうぞ。',
    'tour.blades.d': '設定ひとつで、カルーセルがブレード表示に変わります。システムごとに1枚のブレードがあり、ゲームリストとカバーをそのまま表示。L/Rで短いスワイプ音とともに切り替わり、「最近プレイしたゲーム」も下からすぐに選べます。',
    'tour.blades.alt': 'ブレード表示：システムごとのブレードにゲームリストとカバー',
    'tour.search.t': '探さずに、見つける。',
    'tour.search.d': '検索はすべてのシステムが対象。名前だけでなく、ジャンル、開発元、紹介文まで調べます。ジャンルで検索すれば、名前からはわからないゲームもまとめて見つかります。',
    'tour.search.alt': 'すべてのシステムを検索：「RACING」でジャンルや紹介文からレースゲームを表示',
    'more.f4.t': 'スワイプ音',
    'more.f4.d': 'システムを切り替えると、動く方向に短いスワイプ音が流れます。Lumoraのために作った音で、どちらの表示でも鳴ります。静かにしたいときは、設定の「サウンド」でオフにできます。',
    'more.f5.t': 'まとめて検索',
    'more.f5.d': 'PSPやPS1のゲームも含め、すべてのシステムをひとつの検索欄で。名前、タイトル、ジャンル、開発元、紹介文から探し、名前に一致したものを先に表示します。紹介文はLumora Syncが用意します。',
    'more.f6.t': 'PSPでもっと速く',
    'more.f6.d': 'CPUが次の画面を計算している間に、グラフィックチップが画面を描画します。ヨーロッパの50 Hzのゲームも正しい速さで動き、Neo Geo Pocketのコアは処理時間を約3分の1削減。音声も画面のリフレッシュレートに合わせます。',
    'don.eyebrow': '応援する',
    'don.title': 'Lumoraを気に入っていただけましたか？',
    'don.lead': 'Lumoraは無料で、これからも無料です。開発を応援していただけるなら、寄付をいただけるととてもうれしいです。金額にかかわらず、新機能の開発や実機でのテストに役立てます。',
    'don.cta': 'PayPalで寄付する',
    'don.note': '寄付は任意で、見返りはありません。寄付の有無にかかわらず、Lumoraはオープンソースのままです。',
    'foot.donate': '寄付', 'foot.imprint': '運営者情報', 'foot.privacy': 'プライバシー'
  };

  var META = {
    de: { title: 'Lumora – All-in-One-Emulator für die PSP', nav: 'Seitenbereiche' },
    en: { title: 'Lumora – the all-in-one emulator for PSP', nav: 'Page sections',
          desc: 'Lumora turns your PSP into a retro console: GBA, Game Boy, NES, SNES, Mega Drive, Master System, Game Gear, Neo Geo Pocket, PC Engine, WonderSwan and Atari Lynx in one home screen – with box art, game info and your PSP games. Open source.' },
    es: { title: 'Lumora – el emulador todo en uno para PSP', nav: 'Secciones de la página',
          desc: 'Lumora convierte la PSP en una consola retro: GBA, Game Boy, NES, SNES, Mega Drive, Master System, Game Gear, Neo Geo Pocket, PC Engine, WonderSwan y Atari Lynx en un solo menú de inicio, con carátulas, información y tus juegos de PSP. Código abierto.' },
    fr: { title: 'Lumora – l’émulateur tout-en-un pour PSP', nav: 'Sections de la page',
          desc: 'Lumora fait de la PSP une console rétro' + NB + ': GBA, Game Boy, NES, SNES, Mega Drive, Master System, Game Gear, Neo Geo Pocket, PC Engine, WonderSwan et Atari Lynx dans un seul écran d’accueil, avec jaquettes, fiches de jeu et vos jeux PSP. Open source.' },
    ja: { title: 'Lumora – PSPのためのオールインワンエミュレーター', nav: 'ページ内のセクション',
          desc: 'LumoraはPSPをレトロゲーム機に変えます。GBA、Game Boy、NES、SNES、Mega Drive、Master System、Game Gear、Neo Geo Pocket、PC Engine、WonderSwan、Atari Lynxをひとつのホーム画面に。カバーアート、ゲーム情報、PSPのゲームもいっしょに。オープンソース。' }
  };

  var root = document.documentElement;
  var textEls = Array.prototype.slice.call(document.querySelectorAll('[data-i18n]'));
  var altEls = Array.prototype.slice.call(document.querySelectorAll('[data-i18n-alt]'));
  var shotEls = Array.prototype.slice.call(document.querySelectorAll('img[data-shot]'));
  textEls.forEach(function (el) { el._de = el.innerHTML; });
  altEls.forEach(function (el) { el._de = el.getAttribute('alt'); });
  var descEl = document.querySelector('meta[name="description"]');
  if (descEl) META.de.desc = descEl.getAttribute('content');
  var langButtons = document.querySelectorAll('.lang button');
  var langSelect = document.querySelector('.lang-select select');
  var langCode = document.querySelector('.lang-select .lang-code');

  // Text für Schlüssel k in Sprache lang; null heißt: deutschen HTML-Inhalt verwenden.
  function t(lang, k) {
    if (lang === 'de') return null;
    var d = I18N[lang];
    if (d && d[k] != null) return d[k];
    return I18N.en[k] != null ? I18N.en[k] : null;
  }

  function setLang(lang, remember) {
    if (LANGS.indexOf(lang) < 0) lang = 'en';
    root.lang = lang;
    textEls.forEach(function (el) {
      var v = t(lang, el.getAttribute('data-i18n'));
      el.innerHTML = v != null ? v : el._de;
    });
    altEls.forEach(function (el) {
      var v = t(lang, el.getAttribute('data-i18n-alt'));
      el.setAttribute('alt', v != null ? v : el._de);
    });
    document.title = META[lang].title;
    if (descEl && META[lang].desc) descEl.setAttribute('content', META[lang].desc);
    var nav = document.querySelector('.nav-links');
    if (nav) nav.setAttribute('aria-label', META[lang].nav);
    langButtons.forEach(function (b) {
      b.setAttribute('aria-pressed', String(b.getAttribute('data-lang') === lang));
    });
    if (langSelect) langSelect.value = lang;
    if (langCode) langCode.textContent = lang.toUpperCase();
    var dir = lang === 'de' ? 'img/' : 'img/' + lang + '/';
    shotEls.forEach(function (img) {
      var n = dir + img.getAttribute('data-shot');
      if (img.getAttribute('src') === n + '.jpg') return;
      if (img.hasAttribute('srcset')) img.setAttribute('srcset', n + '-1200.jpg 1200w, ' + n + '.jpg 2880w');
      img.setAttribute('src', n + '.jpg');
    });
    splitWords();
    refreshCounters();
    if (remember) { try { localStorage.setItem('lumora-lang', lang); } catch (e) {} }
    requestTick();
  }
  langButtons.forEach(function (b) {
    b.addEventListener('click', function () { setLang(b.getAttribute('data-lang'), true); });
  });
  if (langSelect) langSelect.addEventListener('change', function () { setLang(langSelect.value, true); });
  // Für Tests in der Konsole: Wörterbücher und Sprachliste.
  window.LUMORA_I18N = { langs: LANGS, dict: I18N };

  /* ================================================================ Hilfen */
  var reduce = window.matchMedia('(prefers-reduced-motion: reduce)');
  function clamp(v, a, b) { return Math.min(b === undefined ? 1 : b, Math.max(a === undefined ? 0 : a, v)); }
  function ease(t) { return t < .5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2; }   // easeInOutCubic
  // Fortschritt einer Szene: 0, wenn ihr Anfang oben ankommt, 1, wenn ihr Ende unten ankommt.
  function progress(el) {
    var r = el.getBoundingClientRect();
    var span = r.height - window.innerHeight;
    return span > 0 ? clamp(-r.top / span) : (r.top < 0 ? 1 : 0);
  }

  /* ================================================================ Statement: Wörter */
  var wordsEl = document.getElementById('words');
  var words = [];
  function splitWords() {
    if (!wordsEl) return;
    var text = wordsEl.textContent.trim();
    var parts, sep = ' ';
    if (root.lang === 'ja') {
      // Japanisch hat keine Leerzeichen: in Wörter/Satzteile zerlegen (sonst Zeichen für Zeichen).
      sep = '';
      if (window.Intl && Intl.Segmenter) {
        parts = Array.from(new Intl.Segmenter('ja', { granularity: 'word' }).segment(text), function (x) { return x.segment; });
      } else {
        parts = Array.from(text);
      }
    } else {
      // Geschützte Leerzeichen (z. B. französisch vor dem Doppelpunkt) nicht als Wortgrenze nehmen.
      parts = text.split(/[^\S\u00a0\u202f]+/);
    }
    wordsEl.innerHTML = parts.map(function (w) {
      return '<span class="w">' + w.replace(/&/g, '&amp;').replace(/</g, '&lt;') + '</span>';
    }).join(sep);
    words = Array.prototype.slice.call(wordsEl.querySelectorAll('.w'));
  }

  /* ================================================================ Szenen */
  var hero = document.querySelector('.hero');
  var device = document.getElementById('device');
  var heroCopy = document.querySelector('.hero-copy');
  var heroOutro = document.querySelector('.hero-outro');
  var screen = device.querySelector('.screen');
  var body = device.querySelector('.device-body');

  var tour = document.querySelector('.tour');
  var steps = tour.querySelectorAll('.step');
  var shots = tour.querySelectorAll('.frame img');
  var dots = tour.querySelectorAll('.dots i');
  var current = -1;

  var statement = document.querySelector('.statement');
  var systems = document.querySelector('.systems');
  var track = document.getElementById('track');
  var syncWin = document.getElementById('syncwin');

  var heroGeo = null;
  function layoutHero() {
    // Das Gerät wird in Endgröße gelayoutet (Bildschirm füllt das Fenster) und anfangs
    // herunterskaliert – so bleibt der Screenshot beim Hineinzoomen scharf.
    var vw = window.innerWidth, vh = window.innerHeight;
    // Querformat: Bildschirm füllt das Fenster. Hochformat: nur die Breite, sonst wäre zu viel abgeschnitten.
    var screenW = (vw < vh ? vw : Math.max(vw, vh * 480 / 272)) * 1.02;
    var bigW = screenW / 0.54;
    device.style.width = bigW + 'px';
    var startW = Math.min(vw * (vw < 600 ? 0.94 : 0.8), 900, (vh * 0.5) / 0.46 * 1.1);
    var copyBottom = heroCopy.offsetTop + heroCopy.offsetHeight;   // ohne Transform-Einfluss
    var room = vh - copyBottom - 56;                               // Platz unter dem Text
    if (room > 120) startW = Math.min(startW, room / 0.46);
    var startH = startW * 0.46;
    // Gerät unter den Text setzen, aber im Fenster halten.
    var targetCenter = Math.min(vh - startH / 2 - 24, Math.max(copyBottom + 28 + startH / 2, vh / 2));
    heroGeo = { s0: startW / bigW, dy0: targetCenter - vh / 2 };
  }

  function renderHero() {
    var p = progress(hero);
    hero.style.setProperty('--p', p.toFixed(4));
    if (reduce.matches) p = 0;
    var z = ease(clamp((p - 0.04) / 0.62));       // Zoom-Phase
    var s = heroGeo.s0 + (1 - heroGeo.s0) * z;
    var dy = heroGeo.dy0 * (1 - z);
    device.style.transform = 'translate(-50%, -50%) translateY(' + dy.toFixed(1) + 'px) scale(' + s.toFixed(5) + ')';
    var c = clamp(p / 0.22);
    heroCopy.style.opacity = (1 - c).toFixed(3);
    heroCopy.style.transform = 'translateY(' + (-c * 80).toFixed(1) + 'px) scale(' + (1 - c * 0.06).toFixed(3) + ')';
    screen.style.setProperty('--glare', (1 - z).toFixed(3));
    body.style.opacity = (1 - clamp((z - 0.7) / 0.3)).toFixed(3);   // Gehäuse am Ende ausblenden
    var o = clamp((p - 0.72) / 0.16);
    screen.style.setProperty('--dim', (o * 0.9).toFixed(3));
    heroOutro.style.opacity = o.toFixed(3);
    heroOutro.style.transform = 'translateY(' + ((1 - o) * 40).toFixed(1) + 'px)';
  }

  function renderTour() {
    var p = progress(tour);
    var n = steps.length;
    var i = reduce.matches ? 0 : Math.min(n - 1, Math.floor(p * n));
    if (i === current) return;
    current = i;
    for (var k = 0; k < n; k++) {
      steps[k].classList.toggle('is-active', reduce.matches || k === i);
      shots[k].classList.toggle('is-active', k === i);
      dots[k].classList.toggle('is-active', k === i);
    }
  }

  function renderStatement() {
    if (!words.length) return;
    var p = reduce.matches ? 1 : clamp((progress(statement) - 0.08) / 0.7);
    var on = Math.round(p * words.length);
    for (var k = 0; k < words.length; k++) words[k].classList.toggle('on', k < on);
  }

  function renderSystems() {
    var p = progress(systems);
    systems.style.setProperty('--p', p.toFixed(4));
    if (reduce.matches) { track.style.transform = ''; return; }
    var max = track.scrollWidth - window.innerWidth + 32;
    var q = clamp((p - 0.04) / 0.92);
    track.style.transform = 'translate3d(' + (-q * Math.max(0, max)).toFixed(1) + 'px,0,0)';
  }

  function renderSync() {
    var r = syncWin.getBoundingClientRect();
    var vh = window.innerHeight;
    // 0, wenn die Oberkante unten ins Bild kommt; 1, wenn sie bei 25 % der Höhe ist.
    var p = clamp((vh - r.top) / (vh * 0.75));
    syncWin.style.setProperty('--p', reduce.matches ? 1 : ease(p).toFixed(4));
  }

  var ticking = false;
  function tick() {
    ticking = false;
    renderHero();
    renderTour();
    renderStatement();
    renderSystems();
    renderSync();
  }
  function requestTick() {
    if (!ticking) { ticking = true; requestAnimationFrame(tick); }
  }

  /* ================================================================ Einblenden + Zähler */
  var supportsView = window.CSS && CSS.supports && CSS.supports('animation-timeline: view()') &&
    CSS.supports('animation-range: entry 0% cover 30%');
  var counters = document.querySelectorAll('[data-count]');
  function fmt(v, dec) {
    var s = v.toFixed(dec);
    return /^(de|es|fr)$/.test(root.lang) ? s.replace('.', ',') : s;   // Dezimalkomma
  }
  // Zahlen nach Sprachwechsel richtig formatieren (Komma/Punkt).
  function refreshCounters() {
    counters.forEach(function (el) {
      el.textContent = fmt(parseFloat(el.getAttribute('data-count')), parseInt(el.getAttribute('data-dec') || '0', 10));
    });
  }
  function runCounter(el) {
    var to = parseFloat(el.getAttribute('data-count'));
    var dec = parseInt(el.getAttribute('data-dec') || '0', 10);
    if (reduce.matches || to === 0) { el.textContent = fmt(to, dec); return; }
    var t0 = null;
    function step(t) {
      if (t0 === null) t0 = t;
      var k = clamp((t - t0) / 1400);
      el.textContent = fmt(to * (1 - Math.pow(1 - k, 3)), dec);
      if (k < 1) requestAnimationFrame(step);
    }
    requestAnimationFrame(step);
  }
  if ('IntersectionObserver' in window) {
    var io = new IntersectionObserver(function (entries) {
      entries.forEach(function (e) {
        if (!e.isIntersecting) return;
        if (e.target.hasAttribute('data-count')) runCounter(e.target);
        else e.target.classList.add('in');
        io.unobserve(e.target);
      });
    }, { rootMargin: '0px 0px -12% 0px' });
    if (!supportsView) document.querySelectorAll('.reveal').forEach(function (el) { io.observe(el); });
    counters.forEach(function (el) { io.observe(el); });
  } else {
    document.querySelectorAll('.reveal').forEach(function (el) { el.classList.add('in'); });
  }

  /* ================================================================ Start */
  setLang(root.lang, false);
  layoutHero();
  tick();
  window.addEventListener('scroll', requestTick, { passive: true });
  window.addEventListener('resize', function () { layoutHero(); current = -1; requestTick(); });
  if (reduce.addEventListener) reduce.addEventListener('change', function () { current = -1; requestTick(); });
})();
