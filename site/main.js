/* Lumora – Projektseite: Sprache und Scroll-Effekte. Kein Framework, keine externen Dateien. */
(function () {
  'use strict';

  /* ================================================================ Sprache */
  // Deutsch steht im HTML; hier die englischen Texte. Beim Umschalten auf DE wird der
  // ursprüngliche HTML-Inhalt wiederhergestellt.
  var EN = {
    'nav.tour': 'Tour', 'nav.systems': 'Systems', 'nav.sync': 'Sync', 'nav.tech': 'Tech', 'nav.release': 'Release',
    'hero.eyebrow': 'Version 0.1 · coming soon',
    'hero.title': 'Eleven consoles.<br><span class="grad">One PSP.</span>',
    'hero.lead': 'Lumora turns your PSP into the retro console it always wanted to be. One home screen for GBA, SNES, Mega Drive &amp; more – with box art, game info and your PSP library.',
    'hero.outroEyebrow': 'Lumora 0.1',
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
    'tour.caption': 'Real captures of Lumora, upscaled 6×. The games shown are fictional demo content. On-device UI is currently German.',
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
    'sync.f2.t': 'Box art &amp; descriptions', 'sync.f2.d': 'Covers from libretro-thumbnails, resized for the PSP. Descriptions from Wikipedia, in English or German.',
    'sync.f3.t': 'Drag &amp; drop', 'sync.f3.d': 'Drop files, folders or ZIPs. Systems, duplicates, BIOS files and PSP ISOs are sorted automatically.',
    'sync.f4.t': 'Stays with you', 'sync.f4.d': 'Runs locally and needs nothing but Python 3 – no install, no account, no game downloads.',
    'tech.eyebrow': 'For techies',
    'tech.title': 'Under the hood.',
    'tech.lead': 'A lean C shell around proven libretro cores – built for 333 MHz and 32 MB of RAM.',
    'tech.s1': 'libretro cores, statically linked', 'tech.s2': 'systems in one menu', 'tech.s3': 'for the complete package', 'tech.s4': 'dependencies for Lumora Sync',
    'tech.c1.t': 'Architecture',
    'tech.c1.d': 'One EBOOT per system, each with its own core. The home screen jumps in via <code>LoadExec</code>, and the game returns exactly where you left off.',
    'tech.c2.t': 'Graphics',
    'tech.c2.d': 'sceGu with an 8888 framebuffer, custom font atlases (Inter as T8 + CLUT) and GU state reset every frame – so no core can mess with the menu.',
    'tech.c3.t': 'Audio',
    'tech.c3.d': 'Resampling to 44.1 kHz with dynamic rate control (±0.5 %): no crackling, no audio drifting away from the picture.',
    'tech.c4.t': 'Launcher',
    'tech.c4.d': 'Reads ISO 9660, CSO and PBP directly – PARAM.SFO, ICON0 and PIC1 included – and boots PSP and PS1 games via the matching custom firmware apitypes.',
    'tech.term1': '# source with all cores',
    'tech.term2': '# build with the pspdev toolchain',
    'tech.credits': 'Lumora stands on the shoulders of',
    'rel.eyebrow': 'First preview release',
    'rel.title': 'Lumora 0.1.<br><span class="grad">Coming soon.</span>',
    'rel.lead': 'The first release is being tested on real hardware right now. Watch the repository on GitHub so you don’t miss it.',
    'rel.cta1': 'View repository', 'rel.cta2': 'See releases',
    'rel.box.t': 'In the box',
    'rel.box.d': '<li>Lumora for PSP (home screen + 9 cores)</li><li>Lumora Sync for Mac, Windows and Linux</li><li>Manual, licenses and full source code</li>',
    'rel.req.t': 'Requirements',
    'rel.req.d': '<li>Any PSP: 1000, 2000, 3000, Go, Street</li><li>Custom firmware, ARK-5 recommended – without it the PSP runs no homebrew</li><li>Your own games – Lumora includes none</li>',
    'rel.faq.t': 'Good to know',
    'rel.faq.d': '<li>Free and open source (MIT, cores under their own licenses)</li><li>On-device interface: German for now</li><li>No commercial redistribution (SNES and Sega core licenses)</li>',
    'foot.legal': 'Lumora is an independent fan project. PlayStation, PSP, Nintendo, Game Boy, SNES, SEGA, Mega Drive, Neo Geo, PC Engine, WonderSwan and Atari Lynx are trademarks of their respective owners. Lumora is not affiliated with any of these companies and includes no games, BIOS or firmware.',
    'foot.license': 'License', 'foot.build': 'Build it yourself'
  };
  var META = {
    de: { title: 'Lumora – All-in-One-Emulator für die PSP', nav: 'Seitenbereiche' },
    en: { title: 'Lumora – the all-in-one emulator for PSP', nav: 'Page sections' }
  };

  var root = document.documentElement;
  var textEls = Array.prototype.slice.call(document.querySelectorAll('[data-i18n]'));
  var altEls = Array.prototype.slice.call(document.querySelectorAll('[data-i18n-alt]'));
  textEls.forEach(function (el) { el._de = el.innerHTML; });
  altEls.forEach(function (el) { el._de = el.getAttribute('alt'); });

  function setLang(lang, remember) {
    root.lang = lang;
    textEls.forEach(function (el) {
      var k = el.getAttribute('data-i18n');
      el.innerHTML = lang === 'en' && EN[k] != null ? EN[k] : el._de;
    });
    altEls.forEach(function (el) {
      var k = el.getAttribute('data-i18n-alt');
      el.setAttribute('alt', lang === 'en' && EN[k] != null ? EN[k] : el._de);
    });
    document.title = META[lang].title;
    var nav = document.querySelector('.nav-links');
    if (nav) nav.setAttribute('aria-label', META[lang].nav);
    document.querySelectorAll('.lang button').forEach(function (b) {
      b.setAttribute('aria-pressed', String(b.getAttribute('data-lang') === lang));
    });
    splitWords();
    if (remember) { try { localStorage.setItem('lumora-lang', lang); } catch (e) {} }
    requestTick();
  }
  document.querySelectorAll('.lang button').forEach(function (b) {
    b.addEventListener('click', function () { setLang(b.getAttribute('data-lang'), true); });
  });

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
    wordsEl.innerHTML = text.split(/\s+/).map(function (w) {
      return '<span class="w">' + w.replace(/&/g, '&amp;').replace(/</g, '&lt;') + '</span>';
    }).join(' ');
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
    return root.lang === 'de' ? s.replace('.', ',') : s;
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
  setLang(root.lang === 'en' ? 'en' : 'de', false);
  layoutHero();
  tick();
  window.addEventListener('scroll', requestTick, { passive: true });
  window.addEventListener('resize', function () { layoutHero(); current = -1; requestTick(); });
  if (reduce.addEventListener) reduce.addEventListener('change', function () { current = -1; requestTick(); });
  // Zahlen nach Sprachwechsel richtig formatieren (Komma/Punkt).
  document.querySelectorAll('.lang button').forEach(function (b) {
    b.addEventListener('click', function () {
      counters.forEach(function (el) {
        el.textContent = fmt(parseFloat(el.getAttribute('data-count')), parseInt(el.getAttribute('data-dec') || '0', 10));
      });
    });
  });
})();
