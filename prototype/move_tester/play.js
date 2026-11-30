// 遊玩模式 (play mode) for the move tester: the game's screens on top of the tester's fighters.
// Title (QR code for the phone) → character select → fight (rounds, timer, HP and energy) → result.
// Player 1 plays with the phone controller (prototype/phone, through prototype/server.py) or the
// keyboard; player 2 is the computer (or a second phone). The fight itself is the tester's: same
// moves, hits, guards, chains and energy, all from data/moves.json.
// Open with ?play, or the 遊玩模式 button. The C++ game will reuse the phone page and its messages.

const ROUND_TIME = 99;          // seconds
const ROUNDS_TO_WIN = 2;
const START_GAP = 1.1;          // body heights between the fighters at the start of a round
const KO_WAIT = 2.6;            // seconds between the K.O. and the next round
const STYLE_INFO = {
  fighter: '拳擊／MMA：最快的拳，連段多，貼身快攻',
  street: '街頭格鬥：連拳連踢，手槍拉開距離，大招抓頸',
  boxer_fx: '試用：新買的拳擊動作包＋Frank 受擊（MK 式）',
  dual_fx: '試用：新買的雙刀動作包（10 招）＋Frank 受擊',
};
// computer opponents: guard = chance to read an attack and block it, react = seconds before it can
// respond, chain = chance to keep a combo going, cool = pause between its attacks
const AI = {
  easy:   { name: '簡單', attack: true, guard: 0.15, react: 0.35, chain: 0.3, cool: [1.0, 2.2] },
  normal: { name: '普通', attack: true, guard: 0.4, react: 0.22, chain: 0.6, cool: [0.5, 1.4] },
  hard:   { name: '困難', attack: true, guard: 0.7, react: 0.12, chain: 0.9, cool: [0.25, 0.8] },
  dummy:  { name: '木樁（不動）', attack: false, guard: 0, react: 1, chain: 0, cool: [1, 1] },
  blocker:{ name: '只會防守', attack: false, guard: 0.7, react: 0.15, chain: 0, cool: [1, 1] },
};
const MODES = [['cpu', '對戰電腦'], ['practice', '練習模式（無限血、不計時）'], ['versus', '雙人對戰（兩支手機）']];
const rand = (a, b) => a + Math.random() * (b - a);

export function initPlay(api){
  const { lib } = api;
  const css = document.createElement('style');
  css.textContent = `
  body.playing { grid-template-columns:1fr !important; }
  body.playing aside, body.playing .timeline, body.playing .hud, body.playing .hp, body.playing .roster { display:none !important; }
  .play { position:absolute; inset:0; pointer-events:none; font-family:"Microsoft JhengHei", system-ui, sans-serif; color:#f4ede2; }
  .play .scr { position:absolute; inset:0; display:none; pointer-events:auto; }
  .play .scr.on { display:flex; }
  .play .dim { background:rgba(10,8,14,.72); }
  .play .title { flex-direction:column; align-items:center; justify-content:center; gap:18px; text-align:center; }
  .play .logo { font-size:64px; font-weight:900; letter-spacing:8px; text-shadow:0 4px 18px #000; }
  .play .logo small { display:block; font-size:16px; letter-spacing:10px; color:#e8a04a; font-weight:600; }
  .play .menu { display:flex; flex-direction:column; gap:8px; min-width:280px; }
  .play .item { padding:10px 18px; border:1px solid #4a4352; border-radius:10px; background:rgba(30,26,36,.85); font-size:18px; cursor:pointer; }
  .play .item.sel { border-color:#e8a04a; background:#e8a04a; color:#1a1410; font-weight:700; }
  .play .item.off { opacity:.4; }
  .play .join { display:flex; gap:20px; align-items:center; background:rgba(20,17,24,.85); border:1px solid #3a3540; border-radius:12px; padding:12px 16px; text-align:left; }
  .play .join svg, .play .join img { width:150px; height:150px; background:#fff; border-radius:6px; }
  .play .join .url { font-size:15px; color:#e8a04a; word-break:break-all; }
  .play .hint { color:#b8b0a4; font-size:13px; }
  .play .pads { font-size:14px; }
  .play .select { flex-direction:column; align-items:center; justify-content:center; gap:14px; }
  .play .cols { display:flex; gap:28px; align-items:flex-start; }
  .play .col { display:flex; flex-direction:column; gap:6px; width:300px; }
  .play .col h3 { margin:0 0 4px; font-size:18px; }
  .play .col.active h3 { color:#e8a04a; }
  .play .card { padding:8px 12px; border:1px solid #4a4352; border-radius:9px; background:rgba(30,26,36,.85); cursor:pointer; }
  .play .card b { font-size:16px; } .play .card div { font-size:12px; color:#b8b0a4; }
  .play .card.sel { border-color:#e8a04a; box-shadow:0 0 0 1px #e8a04a; }
  .play .col.done .card.sel { background:#e8a04a; color:#1a1410; } .play .col.done .card.sel div { color:#3a2a10; }
  .play .bar { position:absolute; top:14px; width:38%; }
  .play .bar.l { left:2%; } .play .bar.r { right:2%; text-align:right; }
  .play .bar .nm { font-size:15px; font-weight:700; text-shadow:0 1px 3px #000; }
  .play .bar .hpb { height:16px; background:#2a2430; border:2px solid #f4ede2; border-radius:3px; overflow:hidden; margin-top:3px; position:relative; }
  .play .bar .hpb i { position:absolute; top:0; bottom:0; background:#e8c14a; transition:width .15s; }
  .play .bar .hpb i.lag { background:#c0504a; transition:width .6s .25s; }
  .play .bar.l .hpb i { right:0; } .play .bar.r .hpb i { left:0; }
  .play .bar .enb { height:7px; background:#1e2a36; border-radius:3px; overflow:hidden; margin-top:3px; width:70%; }
  .play .bar.l .enb { margin-left:auto; } .play .bar .enb i { display:block; height:100%; background:#5ab0e8; }
  .play .bar.r .enb i { margin-left:0; }
  .play .bar .pips { margin-top:3px; font-size:13px; color:#e8a04a; letter-spacing:3px; }
  .play .clock { position:absolute; top:10px; left:50%; transform:translateX(-50%); font-size:38px; font-weight:900; text-shadow:0 2px 6px #000; }
  .play .announce { position:absolute; left:0; right:0; top:34%; text-align:center; font-size:72px; font-weight:900; letter-spacing:6px; text-shadow:0 4px 20px #000; opacity:0; transition:opacity .15s; }
  .play .announce.on { opacity:1; }
  .play .tag { position:absolute; transform:translate(-50%, -100%); font-size:13px; font-weight:800; padding:1px 6px; border-radius:6px; white-space:nowrap; }
  .play .tag.p1 { background:#e8a04a; color:#1a1410; } .play .tag.p2 { background:#5ab0e8; color:#0e1a24; }
  .play .last { position:absolute; left:0; right:0; bottom:16px; text-align:center; font-size:15px; text-shadow:0 1px 3px #000; }
  .play .combo { position:absolute; top:30%; font-weight:900; text-shadow:0 3px 10px #000; opacity:0; transition:opacity .2s; }
  .play .combo.on { opacity:1; } .play .combo b { font-size:54px; color:#e8c14a; } .play .combo span { font-size:20px; margin-left:6px; }
  .play .combo small { display:block; font-size:15px; color:#f4ede2; }
  .play .combo.l { left:4%; } .play .combo.r { right:4%; text-align:right; }
  .play .result { flex-direction:column; align-items:center; justify-content:center; gap:16px; }
  .play .result .win { font-size:56px; font-weight:900; }
  .play .exit { position:absolute; right:10px; bottom:10px; pointer-events:auto; font-size:12px; padding:4px 8px; border-radius:6px; border:1px solid #4a4352; background:rgba(20,17,24,.8); color:#b8b0a4; cursor:pointer; }
  `;
  document.head.appendChild(css);

  const root = document.createElement('div'); root.className = 'play'; root.style.display = 'none';
  root.innerHTML = `
    <div class="scr title dim" id="pTitle">
      <div class="logo">剪影對決<small>SILHOUETTE DUEL</small></div>
      <div class="join"><div id="pQr"></div><div><div><b>用手機當手把</b></div><div class="hint">手機和這台電腦連同一個 Wi-Fi，掃 QR code 或打開：</div>
        <div class="url" id="pUrl">…</div><div class="pads" id="pPads" style="margin-top:6px"></div></div></div>
      <div class="menu" id="pMenu"></div>
      <div class="hint" id="pTitleHint"></div>
    </div>
    <div class="scr select dim" id="pSelect">
      <div class="logo" style="font-size:30px;letter-spacing:4px">選擇流派</div>
      <div class="cols"><div class="col" id="pCol1"></div><div class="col" id="pCol2"></div><div class="col" id="pCol3" style="width:200px"></div></div>
      <div class="hint">搖桿上下選擇，任一攻擊鍵確定，<b>擋</b> 返回（鍵盤：W / S、Enter、Esc）。角色模型之後再換，現在先試招式。</div>
    </div>
    <div class="scr" id="pFight" style="pointer-events:none">
      <div class="bar l"><div class="nm" id="pN1"></div><div class="hpb"><i class="lag" id="pL1"></i><i id="pH1"></i></div><div class="enb"><i id="pE1"></i></div><div class="pips" id="pW1"></div></div>
      <div class="clock" id="pClock">99</div>
      <div class="bar r"><div class="nm" id="pN2"></div><div class="hpb"><i class="lag" id="pL2"></i><i id="pH2"></i></div><div class="enb"><i id="pE2"></i></div><div class="pips" id="pW2"></div></div>
      <div class="tag p1" id="pT1">P1</div><div class="tag p2" id="pT2">CPU</div>
      <div class="announce" id="pAnn"></div>
      <div class="combo l" id="pC1"></div><div class="combo r" id="pC2"></div>
      <div class="last" id="pLast"></div>
    </div>
    <div class="scr result dim" id="pResult">
      <div class="win" id="pWin"></div><div class="hint" id="pScore"></div><div class="menu" id="pResMenu"></div>
    </div>
    <button class="exit" id="pExit">離開遊玩模式（回到招式測試）</button>`;
  document.getElementById('stage').firstElementChild.appendChild(root);
  const $ = id => document.getElementById(id);

  // ---------------- connection to the phone(s) ----------------
  let ws = null, pads = [];
  const padDir = new Map();          // pad -> screen direction held
  const padState = new Map();        // pad -> last state sent (JSON), to send only changes
  function connect(){
    try { ws = new WebSocket(`ws://${location.host}/ws`); } catch { return; }
    ws.onopen = () => ws.send(JSON.stringify({ type: 'hello', role: 'game' }));
    ws.onmessage = e => { let m; try { m = JSON.parse(e.data); } catch { return; } onServer(m); };
    ws.onclose = () => { pads = []; drawPads(); setTimeout(connect, 1500); };
  }
  const toPad = (pad, kind, data) => { if (ws?.readyState === 1) ws.send(JSON.stringify({ type: 'to_pad', pad, kind, ...data })); };
  function onServer(m){
    if (m.type === 'pads') {
      pads = m.pads; for (const p of [...padDir.keys()]) if (!pads.includes(p)) padDir.delete(p);
      padState.clear(); drawPads(); if (screen === 'title') drawMenu();
    } else if (m.type === 'pad') {
      const msg = m.msg;
      lastPad = m.pad;
      if (msg.type === 'dir') { const old = padDir.get(m.pad) ?? 'neutral'; padDir.set(m.pad, msg.dir); onDir(m.pad, msg.dir, old); }
      else if (msg.type === 'press') onPress(m.pad, msg.button);
      else if (msg.type === 'release' && msg.button === 'block') { const who = owner(m.pad); if (who) (who === 1 ? api.A : api.B).holdBlock(false); }
    }
  }
  function drawPads(){
    $('pPads').innerHTML = pads.length ? pads.map(p => `📱 玩家 ${p} 已連線`).join('　') : '<span class="hint">還沒有手機連上（也可以用鍵盤：W A S D 方向，U I J K = 1 2 3 4，L 擋（按住），O 摔，P 大招）</span>';
  }
  async function showJoin(){
    let url = '';
    try { const r = await fetch('/api/lan'); const j = await r.json(); url = `http://${j.ip}:${j.port}/prototype/phone/`; }
    catch { $('pUrl').textContent = '要用手機，請用 prototype/run_game.bat 啟動伺服器（現在的伺服器不支援手機連線）'; return; }
    $('pUrl').textContent = url;
    try {
      if (!window.qrcode) await new Promise((ok, bad) => { const s = document.createElement('script'); s.src = 'https://cdn.jsdelivr.net/npm/qrcode-generator@1.4.4/qrcode.js'; s.onload = ok; s.onerror = bad; document.head.appendChild(s); });
      const q = window.qrcode(0, 'M'); q.addData(url); q.make(); $('pQr').innerHTML = q.createSvgTag({ cellSize: 5, margin: 2, scalable: true });
    } catch { $('pQr').innerHTML = '<div class="hint" style="width:150px">QR code 載入失敗，請手動輸入網址</div>'; }
  }

  // ---------------- input: phones and keyboard become "menu" or "fighter" input ----------------
  // screen direction -> the fighter's own (forward = toward the opponent)
  const rel = (dir, s) => dir === 'neutral' ? 'neutral' : dir.replace('right', s > 0 ? 'forward' : 'back').replace('left', s > 0 ? 'back' : 'forward');
  // which player a phone is: in 雙人對戰 the first two phones are players 1 and 2; otherwise every
  // phone plays player 1 (the one used last), so a phone that reconnected under a new number still works
  const owner = pad => mode !== 'versus' ? 1 : pad === pads[0] ? 1 : pad === pads[1] ? 2 : 0;
  let lastPad = null;
  const padOf = who => mode === 'versus' ? pads[who - 1] : lastPad ?? pads[0];
  function onDir(pad, dir, old){
    if (screen === 'fight') return;   // walking is read every frame
    const v = d => d.startsWith('up') ? -1 : d.startsWith('down') ? 1 : 0;
    const h = d => d.endsWith('right') ? 1 : d.endsWith('left') ? -1 : 0;
    if (v(dir) && v(dir) !== v(old)) menuMove(owner(pad) || 1, v(dir));
    else if (h(dir) && h(dir) !== h(old)) menuMove(owner(pad) || 1, h(dir));
  }
  function onPress(pad, button){
    const who = owner(pad);
    if (screen === 'fight') { if (who) fighterPress(who, button); return; }
    if (['1', '2', '3', '4', 'super', 'throw'].includes(button)) menuOk(who || 1);
    else if (button === 'block') menuBack(who || 1);
  }
  function fighterPress(who, button){
    if (!fightLive()) return;
    const f = who === 1 ? api.A : api.B;
    const dir = rel(padDir.get(padOf(who)) ?? 'neutral', f.s);
    if (button === 'block') f.holdBlock(true, dir); else f.press(button, dir);
  }
  // keyboard: in menus W/S/A/D, J or Enter, I or Esc; in a fight the tester's own keys play player 1
  window.addEventListener('keydown', e => {
    if (!playing) return;
    if (screen === 'fight') {
      const ok = ['KeyW', 'KeyA', 'KeyS', 'KeyD', 'KeyU', 'KeyI', 'KeyJ', 'KeyK', 'KeyL', 'KeyO', 'KeyP', 'Space'].includes(e.code);
      if (!ok || !fightLive()) { e.stopImmediatePropagation(); if (e.code === 'Escape') toTitle(); }
      return;
    }
    e.stopImmediatePropagation();
    if (e.repeat) return;
    if (e.code === 'KeyW' || e.code === 'ArrowUp') menuMove(menuPlayer(), -1);
    else if (e.code === 'KeyS' || e.code === 'ArrowDown') menuMove(menuPlayer(), 1);
    else if (e.code === 'KeyA' || e.code === 'ArrowLeft') menuMove(menuPlayer(), -1);
    else if (e.code === 'KeyD' || e.code === 'ArrowRight') menuMove(menuPlayer(), 1);
    else if (['Enter', 'KeyU', 'KeyI', 'KeyJ', 'KeyK'].includes(e.code)) menuOk(menuPlayer());
    else if (e.code === 'Escape' || e.code === 'KeyL') menuBack(menuPlayer());
  }, true);
  window.addEventListener('keyup', e => { if (playing && screen !== 'fight') e.stopImmediatePropagation(); }, true);
  const menuPlayer = () => screen === 'select' && mode === 'versus' && sel.done[0] ? 2 : 1;

  // ---------------- screens ----------------
  let playing = false, screen = 'title', mode = 'cpu', menuIdx = 0;
  const styles = () => [...lib.styles.values()];
  const sel = { style: [0, 1], ai: 1, done: [false, false, false], col: 0 };
  function show(name){
    screen = name;
    for (const [id, s] of [['pTitle', 'title'], ['pSelect', 'select'], ['pFight', 'fight'], ['pResult', 'result']]) $(id).classList.toggle('on', s === name);
    pushPads();
  }
  function enter(){
    playing = true; document.body.classList.add('playing'); root.style.display = '';
    api.setGameMode(true); api.setSilhouette(true);
    if (!ws) connect();
    showJoin(); drawPads(); toTitle();
  }
  function exit(){
    playing = false; document.body.classList.remove('playing'); root.style.display = 'none';
    api.setGameMode(false); api.setSilhouette(false); api.resetRound(0.8);
    const u = new URL(location.href); u.searchParams.delete('play'); history.replaceState(null, '', u);
  }
  $('pExit').onclick = exit;
  function toTitle(){ show('title'); menuIdx = 0; api.resetRound(START_GAP); drawMenu(); }
  function modeOk(i){ return MODES[i][0] !== 'versus' || pads.length >= 2; }
  function drawMenu(){
    const prog = api.loaded;
    const loading = prog.done < prog.all;
    $('pMenu').innerHTML = MODES.map(([id, name], i) => `<div class="item ${i === menuIdx ? 'sel' : ''} ${modeOk(i) && !loading ? '' : 'off'}" data-i="${i}">${name}</div>`).join('');
    $('pMenu').querySelectorAll('.item').forEach(el => el.onclick = () => { menuIdx = +el.dataset.i; menuOk(1); });
    $('pTitleHint').innerHTML = loading ? `載入招式 ${prog.done} / ${prog.all}…（載完才能開始）` : '搖桿上下選擇，按任一攻擊鍵開始（鍵盤：W / S、Enter）';
  }
  function drawSelect(){
    const st = styles();
    const col = (k, title) => {
      const active = (mode === 'versus' ? !sel.done[k] : sel.col === k) ? 'active' : '', done = sel.done[k] ? 'done' : '';
      return { cls: `col ${active} ${done}`,
        html: `<h3>${title}</h3>` + st.map((s, i) => `<div class="card ${sel.style[k] === i ? 'sel' : ''}" data-k="${k}" data-i="${i}"><b>${s.name}</b><div>${STYLE_INFO[s.id] ?? ''}</div></div>`).join('') };
    };
    const c1 = col(0, '玩家 1'), c2 = col(1, mode === 'versus' ? '玩家 2' : mode === 'practice' ? '練習對手' : '電腦');
    $('pCol1').className = c1.cls; $('pCol1').innerHTML = c1.html;
    $('pCol2').className = c2.cls; $('pCol2').innerHTML = c2.html;
    const aiKeys = mode === 'practice' ? ['dummy', 'blocker', 'easy', 'normal'] : ['easy', 'normal', 'hard'];
    if (mode === 'versus') { $('pCol3').innerHTML = ''; $('pCol3').className = 'col'; }
    else {
      $('pCol3').className = `col ${sel.col === 2 ? 'active' : ''} ${sel.done[2] ? 'done' : ''}`;
      $('pCol3').innerHTML = `<h3>${mode === 'practice' ? '對手動作' : '難度'}</h3>` + aiKeys.map((k, i) => `<div class="card ${sel.ai === i ? 'sel' : ''}" data-k="2" data-i="${i}"><b>${AI[k].name}</b></div>`).join('');
    }
    root.querySelectorAll('#pSelect .card').forEach(el => el.onclick = () => {
      const k = +el.dataset.k; if (mode === 'versus' ? sel.done[k] : k !== sel.col) return;
      if (k === 2) sel.ai = +el.dataset.i; else sel.style[k] = +el.dataset.i;
      menuOk(mode === 'versus' ? k + 1 : 1);
    });
    // preview the chosen styles on the fighters behind the menu
    const a = st[sel.style[0]], b = st[sel.style[1]];
    if (api.A.style !== a) api.A.setStyle(a.id); if (api.B.style !== b) api.B.setStyle(b.id);
  }
  const aiKeys = () => mode === 'practice' ? ['dummy', 'blocker', 'easy', 'normal'] : ['easy', 'normal', 'hard'];
  function menuMove(who, d){
    if (screen === 'title') { do { menuIdx = (menuIdx + d + MODES.length) % MODES.length; } while (!modeOk(menuIdx)); drawMenu(); }
    else if (screen === 'select') {
      const k = mode === 'versus' ? who - 1 : sel.col;
      if (sel.done[k]) return;
      if (k === 2) sel.ai = (sel.ai + d + aiKeys().length) % aiKeys().length;
      else sel.style[k] = (sel.style[k] + d + styles().length) % styles().length;
      drawSelect();
    } else if (screen === 'result') { resIdx = (resIdx + d + 3) % 3; drawResult(); }
  }
  function menuOk(who){
    if (screen === 'title') {
      const p = api.loaded; if (p.done < p.all || !modeOk(menuIdx)) return;
      mode = MODES[menuIdx][0];
      sel.done = [false, false, false]; sel.col = 0; sel.ai = mode === 'practice' ? 0 : 1;
      show('select'); drawSelect();
    } else if (screen === 'select') {
      if (mode === 'versus') {
        const k = who - 1; if (sel.done[k]) return;
        sel.done[k] = true; sel.col = sel.done[0] ? 1 : 0; drawSelect();
        if (sel.done[0] && sel.done[1]) startMatch();
        return;
      }
      sel.done[sel.col] = true;
      if (sel.col < 2) { sel.col++; drawSelect(); } else startMatch();
    } else if (screen === 'result') {
      if (resIdx === 0) startMatch(); else if (resIdx === 1) { sel.done = [false, false, false]; sel.col = 0; show('select'); drawSelect(); } else toTitle();
    }
  }
  function menuBack(who){
    if (screen === 'select') {
      if (mode === 'versus') { const k = who - 1; if (sel.done[k]) { sel.done[k] = false; sel.col = k; drawSelect(); } else if (who === 1) toTitle(); return; }
      if (sel.col > 0 && !sel.done[sel.col]) { sel.col--; sel.done[sel.col] = false; drawSelect(); }
      else if (sel.done[sel.col]) { sel.done[sel.col] = false; drawSelect(); }
      else toTitle();
    } else if (screen === 'result') toTitle();
  }

  // ---------------- the match ----------------
  let round = 0, wins = [0, 0], clock = ROUND_TIME, phase = 'intro', phaseT = 0, ai = null, prevHp = [100, 100], lastShown = '';
  const fightLive = () => screen === 'fight' && phase === 'fight';
  function startMatch(){
    const st = styles();
    api.A.setStyle(st[sel.style[0]].id, false); api.B.setStyle(st[sel.style[1]].id, false);
    const aiKey = mode === 'versus' ? null : aiKeys()[sel.ai];
    ai = aiKey ? new Brain(api, api.B, api.A, AI[aiKey]) : null;
    wins = [0, 0]; round = 0; api.A.energy = 0; api.B.energy = 0;
    $('pN1').textContent = `玩家 1・${st[sel.style[0]].name}`;
    $('pN2').textContent = `${mode === 'versus' ? '玩家 2' : mode === 'practice' ? '練習' : '電腦'}・${st[sel.style[1]].name}${aiKey && mode !== 'versus' ? `（${AI[aiKey].name}）` : ''}`;
    $('pT2').textContent = mode === 'versus' ? 'P2' : 'CPU';
    show('fight'); nextRound();
  }
  function nextRound(){
    round++; clock = ROUND_TIME; api.A.hp = 100; api.B.hp = 100; prevHp = [100, 100];
    api.resetRound(START_GAP); ai?.reset();
    phase = 'intro'; phaseT = 0;
    if (mode === 'practice') { phase = 'fight'; announce('練習開始', 1.0); }
    else announce(`第 ${round} 回合`, 1.1);
  }
  let annT = 0;
  function announce(text, secs){ $('pAnn').textContent = text; $('pAnn').classList.add('on'); annT = secs; }
  let resIdx = 0;
  function drawResult(){
    $('pResMenu').innerHTML = ['再打一場', '重新選流派', '回標題'].map((t, i) => `<div class="item ${i === resIdx ? 'sel' : ''}" data-i="${i}">${t}</div>`).join('');
    $('pResMenu').querySelectorAll('.item').forEach(el => el.onclick = () => { resIdx = +el.dataset.i; menuOk(1); });
  }
  function endRound(winner, why){
    phase = 'ko'; phaseT = 0;
    if (winner) wins[winner - 1]++;
    announce(why === 'time' ? (winner ? '時間到' : '平手') : 'K.O.', 1.8);
    if (winner) buzzBoth(winner);
  }
  function buzzBoth(winner){ for (const [i, p] of pads.entries()) if (owner(p)) toPad(p, 'buzz', { ms: owner(p) === winner ? 60 : 200 }); }

  // per frame (called by the tester after its simulation step)
  api.onFrame(dt => {
    if (!playing) return;
    if (annT > 0 && (annT -= dt) <= 0) $('pAnn').classList.remove('on');
    if (screen === 'title' && Math.random() < 0.05) drawMenu();   // loading progress
    if (screen !== 'fight') { idleFighters(); pushPads(); return; }
    const { A, B } = api;
    phaseT += dt;
    if (phase === 'intro' && phaseT > 1.2) { phase = 'fight'; announce('開打！', 0.7); }
    if (phase === 'fight') {
      walkFromPad(1, A); if (mode === 'versus') walkFromPad(2, B);
      ai?.step(dt);
      if (mode !== 'practice') {
        clock -= dt;
        if (A.hp <= 0 || B.hp <= 0) endRound(A.hp <= 0 && B.hp <= 0 ? 0 : A.hp <= 0 ? 2 : 1, 'ko');
        else if (clock <= 0) { clock = 0; endRound(A.hp === B.hp ? 0 : A.hp > B.hp ? 1 : 2, 'time'); }
      } else {
        for (const f of [A, B]) if (f.hp <= 0 && f.state !== 'react') f.hp = 100;   // practice: refill once it is up again
      }
    } else if (phase === 'ko') {
      A.setWalk(0); B.setWalk(0);
      if (phaseT > KO_WAIT) {
        if (wins[0] >= ROUNDS_TO_WIN || wins[1] >= ROUNDS_TO_WIN) {
          const w = wins[0] > wins[1] ? 1 : 2;
          $('pWin').textContent = w === 1 ? '玩家 1 勝利！' : mode === 'versus' ? '玩家 2 勝利！' : '電腦勝利';
          $('pScore').textContent = `${wins[0]} : ${wins[1]}`;
          resIdx = 0; drawResult(); show('result');
        } else nextRound();
      }
    }
    // hits felt on the phone
    for (const [i, f] of [A, B].entries()) {
      if (f.hp < prevHp[i]) { const p = i === 0 ? padOf(1) : mode === 'versus' ? padOf(2) : null; if (p) toPad(p, 'buzz', { ms: 45 }); const q = i === 0 ? (mode === 'versus' ? padOf(2) : null) : padOf(1); if (q) toPad(q, 'buzz', { ms: 15 }); }
      prevHp[i] = f.hp;
    }
    drawHud(); pushPads();
  });
  function idleFighters(){ api.A.setWalk(0); api.B.setWalk(0); }
  function walkFromPad(who, f){
    const pad = padOf(who);
    if (pad === undefined || !padDir.has(pad)) return;   // keyboard player: the tester's own keys walk
    const d = rel(padDir.get(pad), f.s);
    f.setStick(d);   // logged for specials' motions; 擋 held turns crouching with the stick down
    f.setWalk(d === 'forward' ? 1 : d === 'back' ? -1 : 0);
  }
  function drawHud(){
    const { A, B } = api;
    for (const [k, f] of [[1, A], [2, B]]) {
      $('pH' + k).style.width = `${Math.max(0, f.hp)}%`; $('pL' + k).style.width = `${Math.max(0, f.hp)}%`;
      $('pE' + k).style.width = `${100 * f.energy / lib.energy.max}%`;
      $('pW' + k).textContent = mode === 'practice' ? '' : '●'.repeat(wins[k - 1]) + '○'.repeat(ROUNDS_TO_WIN - wins[k - 1]);
      const p = api.headScreen(f);
      if (p) { $('pT' + k).style.left = `${p.x}px`; $('pT' + k).style.top = `${p.y - 8}px`; }
    }
    $('pClock').textContent = mode === 'practice' ? '∞' : Math.ceil(clock);
    const c = api.combo;
    for (const k of [1, 2]) {
      const on = c && c.who === k && c.hits >= 2;
      $('pC' + k).classList.toggle('on', !!on);
      if (on) $('pC' + k).innerHTML = `<b>${c.hits}</b><span>連擊</span><small>${c.dmg} 傷害</small>`;
    }
    const r = api.result;
    if (mode === 'practice' && r && r !== lastShown) lastShown = r;
    $('pLast').textContent = mode === 'practice' ? lastShown : '';
  }
  // what each phone shows: its fighter's HP and energy, and what the buttons do now
  function pushPads(){
    for (const p of pads) {
      const who = owner(p);
      const f = who === 1 ? api.A : who === 2 ? api.B : null;
      const hint = screen === 'title' ? (who === 1 ? '搖桿上下選模式，拳 確定' : '等玩家 1 選模式')
        : screen === 'select' ? '搖桿選流派，拳 確定，防 返回'
        : screen === 'result' ? '搖桿選擇，拳 確定'
        : who ? '按住擋防禦・搖桿推兩個方向再按鍵＝必殺技' : '觀戰中';
      const supers = f?.style ? Object.values(f.style.controls.super ?? {}).map(id => lib.move(id)?.cost ?? 0).filter(c => c > 0) : [];
      const st = { hint, name: f?.style?.name ?? '', hp: f && screen === 'fight' ? Math.max(0, f.hp) : 100, hpMax: 100,
        energy: f ? Math.floor(f.energy) : 0, energyMax: lib.energy.max, superReady: !!f && supers.length > 0 && f.energy >= Math.min(...supers) };
      const key = JSON.stringify(st);
      if (padState.get(p) !== key) { padState.set(p, key); toPad(p, 'state', st); }
    }
  }

  // the tester's 遊玩模式 button, and ?play in the address
  const btn = document.createElement('button'); btn.className = 'btn'; btn.textContent = '遊玩模式（手機）'; btn.onclick = () => { const u = new URL(location.href); u.searchParams.set('play', ''); history.replaceState(null, '', u); enter(); };
  document.getElementById('rosterOpen')?.parentElement?.appendChild(btn);
  if (new URL(location.href).searchParams.has('play')) enter();
}

// ---------------- the computer opponent ----------------
// Walks into the reach of a move it picked and throws it (a button and direction, a special, a throw,
// or the super when it has the energy), keeps kombo strings going once a blow connects, and reads
// some of the opponent's attacks: it holds 擋 (crouching against a low) until the attack is over.
class Brain {
  constructor(api, me, opp, cfg){ this.api = api; this.me = me; this.opp = opp; this.cfg = cfg; this.reset(); }
  reset(){ this.cool = rand(0.6, 1.2); this.plan = null; this.planT = 0; this.readSeg = null; this.guardPlan = null; this.chainSeg = null; this.drift = 0; this.driftT = 0; this.blocking = 0; }
  options(){
    const { lib, reach, ready } = this.api, st = this.me.style, out = [];
    const add = (button, dir, id, weight, motion) => {
      const m = lib.move(id); if (!m || !ready.has(id) || (m.startPose && m.startPose !== 'stand')) return;
      if (m.hits.some(h => h.hitsDowned)) return;
      if (button === 'super' && m.cost && this.me.energy < m.cost) return;
      const r = reach.get(id); if (!r) return;
      out.push({ button, dir, id, gap: r.hits[0].gap, weight, motion });
    };
    for (const button of ['1', '2', '3', '4']) for (const [dir, id] of Object.entries(st?.controls?.[button] ?? {})) add(button, dir, id, 1);
    for (const [dir, id] of Object.entries(st?.controls?.throw ?? {})) add('throw', dir, id, 0.25);
    for (const [dir, id] of Object.entries(st?.controls?.super ?? {})) add('super', dir, id, 0.6);
    for (const sp of st?.specials ?? []) add(sp.input.slice(-1), 'neutral', sp.move, 0.35, sp.motion.split(','));
    return out;
  }
  step(dt){
    const { me, opp, cfg } = this, H = me.H, dist = me.s * (opp.x - me.x) / H;
    this.cool -= dt;
    // keep a kombo string going once its blow has connected
    const k = me.kombo;
    if (me.state === 'attack' && k?.connected && !k.next && me.anim.seg !== this.chainSeg) {
      this.chainSeg = me.anim.seg;
      const next = k.strings.map(s => s.steps[k.step + 1]).filter(Boolean);
      if (next.length && Math.random() < cfg.chain) {
        const inp = next[Math.floor(Math.random() * next.length)].input;
        const L = inp.slice(0, -1);
        me.press(inp.slice(-1), L === 'F' ? 'forward' : L === 'B' ? 'back' : L === 'D' ? 'down' : L === 'U' ? 'up' : 'neutral');
      }
    }
    // let go of 擋 a moment after the opponent's attack is over
    if (me.blockHeld) {
      if (opp.state === 'attack') this.blocking = 0.25;
      else if ((this.blocking -= dt) <= 0) me.holdBlock(false);
    }
    // read the opponent's attack
    if (opp.state === 'attack' && opp.anim.seg !== this.readSeg) {
      const sinceStart = (opp.anim.seg.t - opp.move.from) / (opp.move.rate || 1);
      if (sinceStart >= cfg.react) { this.readSeg = opp.anim.seg; this.guardPlan = Math.random() < cfg.guard ? opp.anim.seg : null; }
    }
    if (this.guardPlan && this.guardPlan === opp.anim.seg && opp.state === 'attack' && ['idle', 'walk'].includes(me.state)) {
      const h = opp.move.hits[opp.hitIdx];
      if (h && h.level !== 'throw') {
        const toHit = (h.time - opp.anim.seg.t) / (opp.move.rate || 1);
        if (toHit <= 0.12) { me.setWalk(0); me.holdBlock(true, h.level === 'low' ? 'down' : 'neutral'); this.blocking = 0.25; this.guardPlan = null; }
      } else if (h?.level === 'throw' && Math.random() < 0.02) me.setWalk(-1);   // step out of a grab, sometimes
    }
    // a launched opponent: get in and hit it again before it lands (a juggle)
    if (cfg.attack && opp.air && ['idle', 'walk'].includes(me.state) && Math.random() < cfg.chain) {
      const o = this.options().filter(x => x.button !== 'super' && x.button !== 'throw' && !x.motion).sort((a, b) => a.gap - b.gap)[0];
      if (o) { if (dist > o.gap + 0.15) me.setWalk(1); else { me.setWalk(0); me.press(o.button, o.dir); } return; }
    }
    if (!cfg.attack || !['idle', 'walk'].includes(me.state) || opp.isLying) { if (!cfg.attack) me.setWalk(0); return; }
    if (this.guardPlan) { me.setWalk(0); return; }
    if (this.cool > 0) {   // between attacks: drift in and out a little
      if ((this.driftT -= dt) <= 0) { this.driftT = rand(0.3, 0.8); this.drift = dist > 1.4 ? 1 : dist < 0.6 ? -1 : [1, 0, 0, -1][Math.floor(Math.random() * 4)]; }
      me.setWalk(this.drift); return;
    }
    if (!this.plan) {
      const opts = this.options(); if (!opts.length) return;
      const total = opts.reduce((s, o) => s + o.weight, 0); let r = Math.random() * total;
      this.plan = opts.find(o => (r -= o.weight) <= 0) ?? opts[0]; this.planT = 0;
    }
    this.planT += dt;
    const p = this.plan;
    if (this.planT > 2.5) { this.plan = null; this.cool = rand(...cfg.cool); return; }
    if (dist > p.gap + 0.06) me.setWalk(1);
    else if (dist < p.gap - 0.3) me.setWalk(-1);
    else {
      me.setWalk(0);
      if (p.motion) { for (const L of p.motion) me.setStick(L === 'F' ? 'forward' : L === 'B' ? 'back' : L === 'D' ? 'down' : 'up'); }
      me.press(p.button, p.dir);
      me.setStick('neutral');
      this.plan = null; this.cool = rand(...cfg.cool);
    }
  }
  guardFor(level){
    const { lib } = this.api, ids = Object.values(this.me.style?.controls?.guard ?? {});
    return ids.map(id => lib.guards.get(id)).find(g => g && g.type !== 'dodge' && g.blocks.includes(level))
        ?? ids.map(id => lib.guards.get(id)).find(g => g && g.blocks.includes(level)) ?? null;
  }
}
