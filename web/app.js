/* Pitfall 3DS — WebAssembly frontend (Keyboard + Mouse + Mobile Touch + Xbox Gamepad) */
(() => {
  const SCREEN_LENGTH = 60.0;
  const TUNNEL_FLOOR_Y = -12.0;
  const EYE_HEIGHT = 2.2;
  const STORE_KEY = 'pitfall3ds_web_settings_v1';

  const I18N = {
    en: {
      'hud.score': 'SCORE',
      'hud.time': 'TIME',
      'hud.lives': 'LIVES',
      'hud.highScore': 'RECORD',
      'hud.screen': 'SCREEN',
      'hud.treasures': 'TREASURES',
      'hud.logBehind': 'LOG BEHIND!',
      'menu.subtitle': 'UNIFIED C++17 / WEBASSEMBLY EDITION',
      'menu.highScore': 'HIGH SCORE:',
      'menu.rulesTitle': 'CONTROLS (KEYBOARD / MOBILE / XBOX)',
      'menu.moveK': 'MOVE:',
      'menu.moveV': 'W/S, ↑/↓, Touch, Left Stick / D-Pad',
      'menu.actK': 'JUMP / VINE / LADDER:',
      'menu.actV': 'Space / Click / A, B, RT',
      'menu.turnK': 'TURN 180°:',
      'menu.turnV': 'A/D, ←/→, X / LB',
      'menu.extraK': 'EXTRA:',
      'menu.extraV': 'R/Shift Peek | M/Y Map | P/Esc Pause | L Mute',
      'menu.start': 'START EXPEDITION',
      'menu.options': 'OPTIONS',
      'menu.optionsTitle': 'OPTIONS',
      'menu.back': 'BACK',
      'pause.title': 'PAUSED',
      'pause.resume': 'RESUME',
      'pause.restart': 'RESTART',
      'over.title': 'GAME OVER',
      'over.newRecord': '* NEW HIGH SCORE! *',
      'over.score': 'FINAL SCORE:',
      'over.screens': 'SCREEN:',
      'over.treasures': 'TREASURES:',
      'over.highScore': 'HIGH SCORE:',
      'over.retry': 'TRY AGAIN',
      'over.menu': 'MAIN MENU',
      deaths: [
        'You lost all lives!', 'You lost all lives!', "Time's up!",
        'Bitten by a crocodile!', 'Stepped into open croc jaws!',
        'Quicksand opened beneath you!', 'Sank into the abyss / pit!',
        'Burned by the campfire!', 'Impaled on pit spikes!',
        'Crushed on cave ceiling!', 'Stung by a scorpion!', 'Bitten by a rattlesnake!'
      ]
    },
    pt: {
      'hud.score': 'PONTOS',
      'hud.time': 'TEMPO',
      'hud.lives': 'VIDAS',
      'hud.highScore': 'RECORDE',
      'hud.screen': 'TELA',
      'hud.treasures': 'TESOUROS',
      'hud.logBehind': 'TRONCO ATRAS!',
      'menu.subtitle': 'EDICAO UNIFICADA C++17 / WEBASSEMBLY',
      'menu.highScore': 'RECORDE:',
      'menu.rulesTitle': 'CONTROLES (TECLADO / MOBILE / XBOX)',
      'menu.moveK': 'MOVER:',
      'menu.moveV': 'W/S, ↑/↓, Touch, Analogico / D-Pad',
      'menu.actK': 'PULO / CIPO / ESCADA:',
      'menu.actV': 'Espaco / Clique / A, B, RT',
      'menu.turnK': 'VIRAR 180°:',
      'menu.turnV': 'A/D, ←/→, X / LB',
      'menu.extraK': 'EXTRAS:',
      'menu.extraV': 'R/Shift Olhar | M/Y Mapa | P/Esc Pausa | L Som',
      'menu.start': 'INICIAR EXPEDICAO',
      'menu.options': 'OPCOES',
      'menu.optionsTitle': 'OPCOES',
      'menu.back': 'VOLTAR',
      'pause.title': 'PAUSA',
      'pause.resume': 'CONTINUAR',
      'pause.restart': 'REINICIAR',
      'over.title': 'FIM DE JOGO',
      'over.newRecord': '* NOVO RECORDE! *',
      'over.score': 'PONTOS:',
      'over.screens': 'TELA:',
      'over.treasures': 'TESOUROS:',
      'over.highScore': 'RECORDE:',
      'over.retry': 'TENTAR NOVAMENTE',
      'over.menu': 'MENU INICIAL',
      deaths: [
        'Perdeu todas as vidas!', 'Perdeu todas as vidas!', 'Tempo esgotado!',
        'Mordido pelo jacare!', 'Caiu na boca do jacare!',
        'Areia movedica abriu sob voce!', 'Afundou no abismo / poco!',
        'Queimado pela fogueira!', 'Espetado nos espinhos!',
        'Esmagado no teto da caverna!', 'Picado pelo escorpiao!', 'Mordido por cascavel!'
      ]
    }
  };

  function detectMobile() {
    return navigator.userAgentData?.mobile === true ||
      /Android|iPhone|iPad|iPod|Windows Phone|webOS|BlackBerry|Opera Mini/i.test(navigator.userAgent) ||
      (navigator.maxTouchPoints > 0 && window.matchMedia('(pointer: coarse)').matches);
  }

  function loadSettings() {
    try {
      const raw = JSON.parse(localStorage.getItem(STORE_KEY) || '{}');
      return {
        lang: raw.lang === 'pt' ? 'pt' : 'en',
        sound: raw.sound !== false,
        minimap: raw.minimap !== false,
        headBob: raw.headBob !== false,
        crt: raw.crt !== false,
        touch: typeof raw.touch === 'boolean' ? raw.touch : detectMobile(),
        highScore: Number.isFinite(raw.highScore) ? Math.max(0, raw.highScore | 0) : 0
      };
    } catch {
      return { lang: 'en', sound: true, minimap: true, headBob: true, crt: true, touch: detectMobile(), highScore: 0 };
    }
  }

  const prefs = loadSettings();
  function saveSettings() {
    try { localStorage.setItem(STORE_KEY, JSON.stringify(prefs)); } catch {}
  }

  const canvas = document.getElementById('webgl-canvas');
  const mapCanvas = document.getElementById('minimap-canvas');
  const mapCtx = mapCanvas.getContext('2d');
  const crtOverlay = document.getElementById('crt-overlay');
  const deathFade = document.getElementById('death-fade');
  const mobileControls = document.getElementById('mobile-controls');

  const startOverlay = document.getElementById('start-overlay');
  const menuMain = document.getElementById('menu-main');
  const menuOptions = document.getElementById('menu-options');
  const pauseOverlay = document.getElementById('pause-overlay');
  const gameoverOverlay = document.getElementById('gameover-overlay');

  const elScore = document.getElementById('score-display');
  const elTimer = document.getElementById('timer-display');
  const elLives = document.getElementById('lives-display');
  const elRecord = document.getElementById('record-display');
  const elScreen = document.getElementById('screen-display');
  const elTreasures = document.getElementById('treasure-display');
  const elCompUp = document.getElementById('compass-up');
  const elCompDn = document.getElementById('compass-down');
  const elRearLog = document.getElementById('rear-log-prompt');
  const elRearBar = document.getElementById('rear-log-bar');
  const elHighScore = document.getElementById('highscore-display');

  let uiMode = 'menu'; // 'menu' | 'options' | 'playing' | 'paused' | 'gameover'
  let optionsFromPause = false;
  let focusIndex = 0;

  const input = {
    kbFwd: false, kbBwd: false, kbAct: false, kbPeek: false,
    touchFwd: false, touchBwd: false, touchAct: false,
    padFwd: false, padBwd: false, padAct: false, padPeek: false,
    actJust: false, turnJust: false
  };
  const padPrev = { act: false, turn: false, pause: false, map: false, navUp: false, navDn: false, back: false };

  function fmt6(n) { return String(Math.max(0, n | 0)).padStart(6, '0'); }
  function fmt3(n) { return String(Math.max(0, n | 0)).padStart(3, '0'); }

  function applyTexts() {
    const dict = I18N[prefs.lang] || I18N.en;
    document.documentElement.lang = prefs.lang === 'pt' ? 'pt-BR' : 'en';
    document.querySelectorAll('[data-i18n]').forEach((el) => {
      const k = el.getAttribute('data-i18n');
      if (dict[k]) el.textContent = dict[k];
    });
    const pt = prefs.lang === 'pt';
    document.getElementById('btn-lang').textContent = pt ? 'IDIOMA: PORTUGUES' : 'LANGUAGE: ENGLISH';
    document.getElementById('btn-sound').textContent = prefs.sound
      ? (pt ? 'SOM: LIGADO' : 'SOUND: ON') : (pt ? 'SOM: DESLIGADO' : 'SOUND: OFF');
    document.getElementById('btn-minimap').textContent = prefs.minimap
      ? (pt ? 'MINIMAPA: LIGADO' : 'MINIMAP: ON') : (pt ? 'MINIMAPA: DESLIGADO' : 'MINIMAP: OFF');
    document.getElementById('btn-headbob').textContent = prefs.headBob
      ? (pt ? 'BALANCO CAMERA: LIGADO' : 'HEAD BOB: ON') : (pt ? 'BALANCO CAMERA: DESLIGADO' : 'HEAD BOB: OFF');
    document.getElementById('btn-crt').textContent = prefs.crt ? 'CRT: ON' : 'CRT: OFF';
    document.getElementById('btn-touch-toggle').textContent = prefs.touch ? 'TOUCH: ON' : 'TOUCH: OFF';
    document.getElementById('btn-fullscreen').textContent = document.fullscreenElement
      ? (pt ? 'TELA CHEIA: ON' : 'FULLSCREEN: ON') : (pt ? 'TELA CHEIA: OFF' : 'FULLSCREEN: OFF');
    crtOverlay.classList.toggle('crt-off', !prefs.crt);
    mobileControls.classList.toggle('touch-visible', prefs.touch);
    document.body.classList.toggle('minimap-on', prefs.minimap);
    elHighScore.textContent = fmt6(prefs.highScore);
    elRecord.textContent = fmt6(prefs.highScore);
  }

  function activeMenuButtons() {
    if (uiMode === 'menu') return [...menuMain.querySelectorAll('.menu-item')];
    if (uiMode === 'options') return [...menuOptions.querySelectorAll('.opt-item')];
    if (uiMode === 'paused') return [...pauseOverlay.querySelectorAll('.pause-item')];
    if (uiMode === 'gameover') return [...gameoverOverlay.querySelectorAll('.over-item')];
    return [];
  }

  function updateMenuFocus() {
    document.querySelectorAll('.menu-focus').forEach((el) => el.classList.remove('menu-focus'));
    const btns = activeMenuButtons();
    if (btns.length === 0) return;
    focusIndex = ((focusIndex % btns.length) + btns.length) % btns.length;
    btns[focusIndex].classList.add('menu-focus');
  }

  function setUiMode(mode) {
    uiMode = mode;
    focusIndex = 0;
    document.body.classList.toggle('playing', mode === 'playing');
    startOverlay.classList.toggle('hidden', mode !== 'menu' && mode !== 'options');
    menuMain.classList.toggle('hidden', mode !== 'menu');
    menuOptions.classList.toggle('hidden', mode !== 'options');
    pauseOverlay.classList.toggle('hidden', mode !== 'paused');
    gameoverOverlay.classList.toggle('hidden', mode !== 'gameover');
    updateMenuFocus();
  }

  function drawMinimap(hud) {
    if (!prefs.minimap || uiMode !== 'playing') return;
    const W = mapCanvas.width, H = mapCanvas.height;
    const ctx = mapCtx;
    const startZ = hud.startZ;
    const clamp01 = (v) => Math.max(0, Math.min(1, v));

    ctx.clearRect(0, 0, W, H);
    if (!hud.inTunnel) {
      const groundY = 52;
      const zx = (z) => clamp01((startZ - z) / SCREEN_LENGTH) * W;

      ctx.fillStyle = 'rgba(2, 32, 8, 0.78)';
      ctx.fillRect(0, 0, W, H);
      ctx.strokeStyle = 'rgba(80, 255, 120, 0.9)';
      ctx.lineWidth = 1;
      ctx.strokeRect(0.5, 0.5, W - 1, H - 1);
      ctx.fillStyle = 'rgba(120, 255, 150, 0.95)';
      ctx.fillRect(0, groundY, W, 2);

      for (const p of hud.pits) {
        const x0 = zx(p.z1), x1 = zx(p.z0), pw = Math.max(2, x1 - x0);
        if (p.t === 6) ctx.fillStyle = 'rgba(40, 140, 255, 0.95)'; // water
        else if (p.t === 5) ctx.fillStyle = 'rgba(20, 20, 20, 0.96)'; // tar
        else ctx.fillStyle = '#000'; // ladder shaft
        ctx.fillRect(x0, groundY - 3, pw, 8);
        if (p.t === 4 && p.l) {
          const lx = zx(p.c);
          ctx.fillStyle = '#fff';
          ctx.fillRect(lx - 3, groundY + 5, 2, H - groundY - 6);
          ctx.fillRect(lx + 1, groundY + 5, 2, H - groundY - 6);
          for (let ry = groundY + 8; ry < H - 2; ry += 4) ctx.fillRect(lx - 3, ry, 6, 1);
        }
      }
      for (const q of hud.qs) {
        const fullW = Math.abs(zx(q.z - q.r) - zx(q.z + q.r));
        const ow = fullW * q.f;
        if (ow >= 1) {
          ctx.fillStyle = 'rgba(0, 0, 0, 0.96)';
          ctx.fillRect(zx(q.z) - ow * 0.5, groundY - 3, ow, 8);
        }
      }
      ctx.fillStyle = 'rgb(255, 235, 60)';
      for (const tz of hud.treasures) ctx.fillRect(zx(tz) - 2, groundY - 11, 4, 4);

      for (const v of hud.vines) {
        const ax = zx(v.cz), tx = zx(v.tz);
        const handLift = Math.max(0, v.ty - EYE_HEIGHT) * 9.0;
        const ty = groundY - 2 - handLift - 14;
        ctx.strokeStyle = 'rgba(140, 255, 170, 0.85)';
        ctx.lineWidth = 1.5;
        ctx.beginPath(); ctx.moveTo(ax, 1); ctx.lineTo(tx, ty); ctx.stroke();
        ctx.fillStyle = 'rgb(210, 255, 220)';
        ctx.fillRect(tx - 1.5, ty - 1.5, 3, 3);
      }
      for (const c of hud.crocs) {
        const cx = zx(c.z);
        ctx.fillStyle = c.o ? 'rgb(255, 60, 40)' : 'rgb(80, 220, 100)';
        ctx.fillRect(cx - 6, groundY - 7, 12, 5);
        if (c.o) ctx.fillRect(cx + 5, groundY - 9, 4, 7);
      }
      for (const l of hud.logs) {
        if (l.r) {
          ctx.fillStyle = 'rgb(255, 180, 80)';
          ctx.beginPath(); ctx.arc(zx(l.z), groundY - 6, 4.5, 0, Math.PI * 2); ctx.fill();
        } else {
          ctx.fillStyle = 'rgb(170, 110, 50)';
          ctx.fillRect(zx(l.z) - 4, groundY - 9, 8, 8);
        }
      }
      ctx.fillStyle = 'rgb(255, 140, 30)';
      for (const fz of hud.fires) ctx.fillRect(zx(fz) - 2, groundY - 12, 4, 11);
      ctx.fillStyle = 'rgb(255, 60, 60)';
      for (const sz of hud.snakes) ctx.fillRect(zx(sz) - 3, groundY - 6, 6, 5);

      // Harry marker
      const hx = zx(hud.pz);
      const lift = Math.max(0, hud.py) * 9.0;
      const topY = groundY - 2 - lift - 14;
      ctx.fillStyle = '#fff';
      ctx.fillRect(hx - 1.5, topY, 3, 14);
      ctx.fillRect(hx - 1.5, topY - 4, 3, 3);
      ctx.fillRect(hud.north ? hx + 2 : hx - 4, topY + 4, 2, 2);
    } else {
      // Current-screen underground cave radar (matches 3DS hud2d.cpp)
      const ceilY = 10, floorY = 62;
      const zx = (z) => 6 + clamp01((startZ - z) / SCREEN_LENGTH) * (W - 12);

      ctx.fillStyle = 'rgba(26, 16, 8, 0.90)';
      ctx.fillRect(0, 0, W, H);
      ctx.strokeStyle = 'rgba(220, 145, 70, 0.95)';
      ctx.lineWidth = 1;
      ctx.strokeRect(0.5, 0.5, W - 1, H - 1);

      ctx.fillStyle = 'rgb(72, 48, 28)';
      ctx.fillRect(1, ceilY, W - 2, 6);
      ctx.fillStyle = 'rgb(140, 96, 52)';
      ctx.fillRect(1, floorY, W - 2, 4);

      for (const s of hud.shafts) {
        if (s.o) {
          const sx0 = zx(s.z1), sx1 = zx(s.z0);
          ctx.fillStyle = 'rgb(8, 5, 3)';
          ctx.fillRect(sx0, 2, Math.max(4, sx1 - sx0), ceilY + 4);
        }
        if (s.l) {
          const lx = zx(s.c);
          ctx.fillStyle = 'rgb(245, 240, 225)';
          ctx.fillRect(lx - 3, 2, 2, floorY - 2);
          ctx.fillRect(lx + 1, 2, 2, floorY - 2);
          for (let ry = 5; ry < floorY - 1; ry += 5) ctx.fillRect(lx - 3, ry, 6, 1);
        }
      }
      for (const wz of hud.walls) {
        const wx = zx(wz), wt = ceilY + 6, wh = floorY - wt;
        ctx.fillStyle = 'rgb(195, 72, 48)';
        ctx.fillRect(wx - 3, wt, 6, wh);
        ctx.fillStyle = 'rgb(220, 200, 175)';
        for (let my = wt + 5; my < floorY - 1; my += 6) ctx.fillRect(wx - 3, my, 6, 1);
      }
      for (const sc of hud.scorpions) {
        const sx = zx(sc.z);
        ctx.fillStyle = 'rgb(255, 65, 35)';
        ctx.fillRect(sx - 4, floorY - 5, 8, 4);
        ctx.fillStyle = 'rgb(0, 255, 255)';
        ctx.fillRect(sc.mr ? sx + 2 : sx - 4, floorY - 4, 2, 2);
        const tailX = sc.mr ? sx - 4 : sx + 2;
        ctx.fillStyle = 'rgb(255, 65, 35)';
        ctx.fillRect(tailX, floorY - 10, 2, 5);
        ctx.fillStyle = 'rgb(255, 235, 40)';
        ctx.fillRect(sc.mr ? tailX + 1 : tailX - 1, floorY - 11, 2, 2);
      }

      const hx = zx(hud.pz);
      const lift = Math.max(0, hud.py - TUNNEL_FLOOR_Y) * 8.0;
      const topY = Math.max(12, Math.min(floorY - 16, floorY - 2 - lift - 14));
      ctx.fillStyle = '#fff';
      ctx.fillRect(hx - 1.5, topY, 3, 14);
      ctx.fillRect(hx - 1.5, topY - 4, 3, 3);
      ctx.fillRect(hud.north ? hx + 2 : hx - 4, topY + 4, 2, 2);
    }
  }

  function pollGamepad(api) {
    const pads = navigator.getGamepads ? navigator.getGamepads() : null;
    let gp = null;
    if (pads) {
      for (const p of pads) { if (p && p.connected) { gp = p; break; } }
    }
    if (!gp) {
      input.padFwd = input.padBwd = input.padAct = input.padPeek = false;
      return;
    }
    const btn = (i) => !!(gp.buttons[i] && gp.buttons[i].pressed);
    const axisY = gp.axes.length > 1 ? gp.axes[1] : 0;

    const up = btn(12) || axisY < -0.45;
    const dn = btn(13) || axisY > 0.45;
    const act = btn(0) || btn(1) || btn(7) || btn(5); // A, B, RT, RB
    const turn = btn(2) || btn(3) || btn(4) || btn(14) || btn(15); // X, Y, LB, D-Pad L/R
    const peek = btn(6); // LT
    const pause = btn(9); // Start
    const mapBtn = btn(8); // Back/Select
    const back = btn(1); // B

    if (uiMode === 'playing') {
      input.padFwd = up;
      input.padBwd = dn;
      input.padAct = act;
      input.padPeek = peek;
      if (act && !padPrev.act) input.actJust = true;
      if (turn && !padPrev.turn) input.turnJust = true;
      if (pause && !padPrev.pause) { api.setPaused(1); setUiMode('paused'); }
      if (mapBtn && !padPrev.map) { prefs.minimap = !prefs.minimap; api.setMinimap(prefs.minimap ? 1 : 0); saveSettings(); applyTexts(); }
    } else {
      input.padFwd = input.padBwd = input.padAct = input.padPeek = false;
      const btns = activeMenuButtons();
      if (up && !padPrev.navUp) { focusIndex--; updateMenuFocus(); }
      if (dn && !padPrev.navDn) { focusIndex++; updateMenuFocus(); }
      if (pause && !padPrev.pause) {
        if (uiMode === 'paused') { api.setPaused(0); setUiMode('playing'); }
        else if (uiMode === 'menu' || uiMode === 'gameover') { api.startRun(); setUiMode('playing'); }
      }
      if (back && !padPrev.back) {
        if (uiMode === 'options') setUiMode(optionsFromPause ? 'paused' : 'menu');
        else if (uiMode === 'paused') { api.setPaused(0); setUiMode('playing'); }
      } else if (act && !padPrev.act && btns[focusIndex]) {
        btns[focusIndex].click();
      }
    }

    padPrev.act = act; padPrev.turn = turn; padPrev.pause = pause;
    padPrev.map = mapBtn; padPrev.navUp = up; padPrev.navDn = dn; padPrev.back = back;
  }

  function resize(api) {
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const w = Math.max(1, Math.floor(window.innerWidth * dpr));
    const h = Math.max(1, Math.floor(window.innerHeight * dpr));
    if (canvas.width !== w || canvas.height !== h) {
      canvas.width = w;
      canvas.height = h;
    }
    api.resize(w, h);
  }

  window.Module = window.Module || {};
  window.Module.onRuntimeInitialized = () => {
    const api = {
      init: Module.cwrap('web_init', 'number', ['number', 'number']),
      resize: Module.cwrap('web_resize', null, ['number', 'number']),
      setInput: Module.cwrap('web_set_input', null, ['number', 'number', 'number', 'number', 'number', 'number']),
      startRun: Module.cwrap('web_start_run', null, []),
      setPaused: Module.cwrap('web_set_paused', null, ['number']),
      returnMenu: Module.cwrap('web_return_menu', null, []),
      setSound: Module.cwrap('web_set_sound', null, ['number']),
      setLang: Module.cwrap('web_set_lang', null, ['number']),
      setMinimap: Module.cwrap('web_set_minimap', null, ['number']),
      setHeadBob: Module.cwrap('web_set_headbob', null, ['number']),
      setHighScore: Module.cwrap('web_set_high_score', null, ['number']),
      stepAndRender: Module.cwrap('web_step_and_render', null, ['number']),
      getHudJson: Module.cwrap('web_get_hud_json', 'string', [])
    };

    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const iw = Math.max(1, Math.floor(window.innerWidth * dpr));
    const ih = Math.max(1, Math.floor(window.innerHeight * dpr));
    canvas.width = iw; canvas.height = ih;
    if (!api.init(iw, ih)) {
      alert('WebGL2 is required to run Pitfall 3DS Web.');
      return;
    }

    api.setLang(prefs.lang === 'pt' ? 0 : 1);
    api.setSound(prefs.sound ? 1 : 0);
    api.setMinimap(prefs.minimap ? 1 : 0);
    api.setHeadBob(prefs.headBob ? 1 : 0);
    api.setHighScore(prefs.highScore);
    applyTexts();
    setUiMode('menu');

    window.addEventListener('resize', () => resize(api));
    document.addEventListener('fullscreenchange', applyTexts);

    // Menu buttons
    document.getElementById('start-btn').addEventListener('click', () => { api.startRun(); setUiMode('playing'); });
    document.getElementById('options-btn').addEventListener('click', () => { optionsFromPause = false; setUiMode('options'); });
    document.getElementById('options-back-btn').addEventListener('click', () => setUiMode(optionsFromPause ? 'paused' : 'menu'));
    document.getElementById('btn-hud-pause').addEventListener('click', () => {
      if (uiMode === 'playing') { api.setPaused(1); setUiMode('paused'); }
    });
    document.getElementById('resume-btn').addEventListener('click', () => { api.setPaused(0); setUiMode('playing'); });
    document.getElementById('pause-options-btn').addEventListener('click', () => { optionsFromPause = true; setUiMode('options'); });
    document.getElementById('pause-restart-btn').addEventListener('click', () => { api.startRun(); setUiMode('playing'); });
    document.getElementById('pause-menu-btn').addEventListener('click', () => { api.returnMenu(); setUiMode('menu'); });
    document.getElementById('restart-btn').addEventListener('click', () => { api.startRun(); setUiMode('playing'); });
    document.getElementById('menu-btn').addEventListener('click', () => { api.returnMenu(); setUiMode('menu'); });

    document.getElementById('btn-lang').addEventListener('click', () => {
      prefs.lang = prefs.lang === 'en' ? 'pt' : 'en';
      api.setLang(prefs.lang === 'pt' ? 0 : 1);
      saveSettings(); applyTexts();
    });
    document.getElementById('btn-sound').addEventListener('click', () => {
      prefs.sound = !prefs.sound;
      api.setSound(prefs.sound ? 1 : 0);
      saveSettings(); applyTexts();
    });
    document.getElementById('btn-minimap').addEventListener('click', () => {
      prefs.minimap = !prefs.minimap;
      api.setMinimap(prefs.minimap ? 1 : 0);
      saveSettings(); applyTexts();
    });
    document.getElementById('btn-headbob').addEventListener('click', () => {
      prefs.headBob = !prefs.headBob;
      api.setHeadBob(prefs.headBob ? 1 : 0);
      saveSettings(); applyTexts();
    });
    document.getElementById('btn-crt').addEventListener('click', () => {
      prefs.crt = !prefs.crt; saveSettings(); applyTexts();
    });
    document.getElementById('btn-touch-toggle').addEventListener('click', () => {
      prefs.touch = !prefs.touch; saveSettings(); applyTexts();
    });
    document.getElementById('btn-fullscreen').addEventListener('click', () => {
      if (!document.fullscreenElement) document.documentElement.requestFullscreen?.().catch(() => {});
      else document.exitFullscreen?.().catch(() => {});
    });

    // Keyboard controls
    window.addEventListener('keydown', (e) => {
      if (['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Space'].includes(e.code)) e.preventDefault();
      if (e.code === 'KeyL') { prefs.sound = !prefs.sound; api.setSound(prefs.sound ? 1 : 0); saveSettings(); applyTexts(); return; }
      if (e.code === 'KeyM' || e.code === 'KeyY') {
        if (uiMode === 'playing') { prefs.minimap = !prefs.minimap; api.setMinimap(prefs.minimap ? 1 : 0); saveSettings(); applyTexts(); }
        return;
      }
      if (e.code === 'Escape' || e.code === 'KeyP') {
        if (uiMode === 'playing') { api.setPaused(1); setUiMode('paused'); }
        else if (uiMode === 'paused') { api.setPaused(0); setUiMode('playing'); }
        else if (uiMode === 'options') setUiMode(optionsFromPause ? 'paused' : 'menu');
        return;
      }
      if (uiMode !== 'playing') {
        const btns = activeMenuButtons();
        if (e.code === 'ArrowUp' || e.code === 'KeyW') { focusIndex--; updateMenuFocus(); }
        else if (e.code === 'ArrowDown' || e.code === 'KeyS') { focusIndex++; updateMenuFocus(); }
        else if ((e.code === 'Space' || e.code === 'Enter') && !e.repeat && btns[focusIndex]) btns[focusIndex].click();
        return;
      }
      if (e.code === 'KeyW' || e.code === 'ArrowUp') input.kbFwd = true;
      else if (e.code === 'KeyS' || e.code === 'ArrowDown') input.kbBwd = true;
      else if (e.code === 'KeyR' || e.code === 'ShiftLeft' || e.code === 'ShiftRight') input.kbPeek = true;
      else if (e.code === 'Space' || e.code === 'Enter') {
        input.kbAct = true;
        if (!e.repeat) input.actJust = true;
      } else if ((e.code === 'KeyA' || e.code === 'ArrowLeft' || e.code === 'KeyD' || e.code === 'ArrowRight' || e.code === 'KeyX') && !e.repeat) {
        input.turnJust = true;
      }
    });
    window.addEventListener('keyup', (e) => {
      if (e.code === 'KeyW' || e.code === 'ArrowUp') input.kbFwd = false;
      else if (e.code === 'KeyS' || e.code === 'ArrowDown') input.kbBwd = false;
      else if (e.code === 'KeyR' || e.code === 'ShiftLeft' || e.code === 'ShiftRight') input.kbPeek = false;
      else if (e.code === 'Space' || e.code === 'Enter') input.kbAct = false;
    });

    // Mouse jump on desktop when touch controls are hidden
    window.addEventListener('mousedown', (e) => {
      if (e.button !== 0 || uiMode !== 'playing' || prefs.touch) return;
      if (e.target.closest('button, a, input, select')) return;
      input.kbAct = true;
      input.actJust = true;
    });
    window.addEventListener('mouseup', (e) => {
      if (e.button !== 0) return;
      input.kbAct = false;
    });

    // Touch controls
    const bindHold = (id, field, alsoActJust = false) => {
      const el = document.getElementById(id);
      const down = (e) => { e.preventDefault(); el.setPointerCapture?.(e.pointerId); input[field] = true; if (alsoActJust) input.actJust = true; };
      const up = () => { input[field] = false; };
      el.addEventListener('pointerdown', down);
      ['pointerup', 'pointercancel', 'lostpointercapture', 'pointerleave'].forEach((ev) => el.addEventListener(ev, up));
    };
    bindHold('btn-forward', 'touchFwd');
    bindHold('btn-backward', 'touchBwd');
    bindHold('btn-action', 'touchAct', true);
    document.getElementById('btn-turn').addEventListener('pointerdown', (e) => {
      e.preventDefault(); input.turnJust = true;
    });

    let lastMs = performance.now();
    function frame(nowMs) {
      const delta = Math.min(0.08, Math.max(0.0, (nowMs - lastMs) * 0.001));
      lastMs = nowMs;

      pollGamepad(api);
      api.setInput(
        (input.kbFwd || input.touchFwd || input.padFwd) ? 1 : 0,
        (input.kbBwd || input.touchBwd || input.padBwd) ? 1 : 0,
        (input.kbAct || input.touchAct || input.padAct) ? 1 : 0,
        input.actJust ? 1 : 0,
        input.turnJust ? 1 : 0,
        (input.kbPeek || input.padPeek) ? 1 : 0
      );
      input.actJust = false;
      input.turnJust = false;

      api.stepAndRender(delta);

      let hud;
      try { hud = JSON.parse(api.getHudJson()); } catch { hud = null; }
      if (hud) {
        if (hud.highScore > prefs.highScore) {
          prefs.highScore = hud.highScore;
          saveSettings();
          elHighScore.textContent = fmt6(prefs.highScore);
        }
        elScore.textContent = fmt6(hud.score);
        const totalSec = Math.ceil(Math.max(0, hud.time));
        elTimer.textContent = `${String(Math.floor(totalSec / 60)).padStart(2, '0')}:${String(totalSec % 60).padStart(2, '0')}`;
        elTimer.classList.toggle('urgent', totalSec < 60);
        elLives.innerHTML = Array(Math.max(0, Math.min(3, hud.lives))).fill('<span class="life-icon">▲</span>').join('');
        elRecord.textContent = fmt6(prefs.highScore);
        elScreen.textContent = fmt3(hud.room);
        elTreasures.textContent = String(hud.treasures);
        elCompUp.classList.toggle('active', !!hud.north);
        elCompDn.classList.toggle('active', !hud.north);
        deathFade.style.opacity = String(1.0 - hud.deathFade);

        if (hud.rearLog >= 0 && uiMode === 'playing') {
          elRearLog.classList.remove('hidden');
          elRearBar.style.width = `${10 + hud.rearLog * 90}%`;
        } else {
          elRearLog.classList.add('hidden');
        }

        if (hud.state === 4 && uiMode !== 'gameover') {
          const dict = I18N[prefs.lang] || I18N.en;
          document.getElementById('gameover-reason').textContent = dict.deaths[hud.deathReason] || dict.deaths[0];
          document.getElementById('new-record').classList.toggle('hidden', !hud.newRecord);
          document.getElementById('final-score').textContent = fmt6(hud.score);
          document.getElementById('final-screens').textContent = fmt3(hud.room);
          document.getElementById('final-treasures').textContent = String(hud.treasures);
          document.getElementById('final-highscore').textContent = fmt6(prefs.highScore);
          setUiMode('gameover');
        }
        drawMinimap(hud);
      }

      requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame);
  };
})();
