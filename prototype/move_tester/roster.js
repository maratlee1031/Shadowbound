// 角色配招: choosing which moves each character gets, before they are put on buttons and tilt
// directions. Every move in the library is listed (click one to watch it in the tester); drag it
// into a character's 一般招 box (costs no energy) or 大招 box (costs energy). A move can go to
// several characters. The picks stay in this browser (localStorage) and can be exported as JSON.
const KEY = 'sd.roster.v1';
const SLOTS = 6;
const KINDS = ['normal', 'super'];
const KIND_LABEL = { normal: '一般招（不耗能量）', super: '大招（耗能量）' };
const SUPER_HINT = '建議 3–4 招';
const blank = i => ({ name: `角色${'一二三四五六'[i]}`, normal: [], super: [] });

export class RosterBoard {
  // root: the element to fill. preview(move): play it in the tester. isReady(id): its clips are
  // loaded. kindName(kind) / levelColor: labels. describe(move): one line of its data.
  constructor(root, { lib, preview, isReady, kindName, describe }){
    Object.assign(this, { root, lib, preview, isReady, kindName, describe });
    this.state = this.load();
    this.sel = null;
    this.filter = '';
    this.hideUsed = false;
    this.build();
  }

  // ----- the picks -----
  load(){
    try {
      const s = JSON.parse(localStorage.getItem(KEY));
      if (Array.isArray(s?.chars) && s.chars.length === SLOTS) return s;
    } catch { /* private window or blocked storage: start empty */ }
    return { chars: Array.from({ length: SLOTS }, (_, i) => blank(i)) };
  }
  save(){ try { localStorage.setItem(KEY, JSON.stringify(this.state)); } catch { /* not kept: fine */ } }
  // how many characters have this move (in either box)
  uses(id){ return this.state.chars.filter(c => c.normal.includes(id) || c.super.includes(id)).length; }
  put(id, c, kind, from){
    if (!this.lib.move(id)) return;
    const list = this.state.chars[c][kind];
    if (!list.includes(id)) list.push(id);
    if (from && !(from.c === c && from.kind === kind)) this.take(id, from.c, from.kind);
    this.changed();
  }
  take(id, c, kind){
    const list = this.state.chars[c][kind], i = list.indexOf(id);
    if (i >= 0) list.splice(i, 1);
  }
  changed(){ this.save(); this.drawChars(); this.drawPalette(); }

  // ----- export / import -----
  toJSON(){
    const named = ids => ids.map(id => ({ id, name: this.lib.move(id)?.name ?? id }));
    return { version: 1, characters: this.state.chars.map(c => ({ name: c.name, normal: named(c.normal), super: named(c.super) })) };
  }
  fromJSON(data){
    const chars = data?.characters;
    if (!Array.isArray(chars)) throw new Error('不是配招檔（找不到 characters）');
    const ids = list => (list ?? []).map(x => typeof x === 'string' ? x : x?.id).filter(id => this.lib.move(id));
    this.state = { chars: Array.from({ length: SLOTS }, (_, i) => chars[i]
      ? { name: String(chars[i].name ?? blank(i).name), normal: ids(chars[i].normal), super: ids(chars[i].super) }
      : blank(i)) };
    this.changed();
  }
  download(){
    const blob = new Blob([JSON.stringify(this.toJSON(), null, 2)], { type: 'application/json' });
    const a = Object.assign(document.createElement('a'), { href: URL.createObjectURL(blob), download: 'roster.json' });
    a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 1000);
  }

  // ----- the page -----
  build(){
    this.root.innerHTML = `
      <div class="rhead">
        <h1>角色配招</h1>
        <button class="btn" data-act="close">回到招式測試</button>
      </div>
      <div class="hint">點左邊的招式看動作，再拖到右邊角色的格子裡（也可以點格子下的「＋ 加入選取的招」）。
        一般招不耗能量；大招要耗能量，每個角色${SUPER_HINT}。同一招可以給好幾個角色。拖格子裡的招可以換格子，按 × 拿掉。
        之後再決定每一招對應哪個方向和按鍵。</div>
      <div class="rsel" data-ref="sel"><span class="hint">還沒選招</span></div>
      <div class="rtools">
        <button class="btn" data-act="export">匯出 JSON</button>
        <button class="btn" data-act="copy">複製 JSON</button>
        <label class="btn">匯入 JSON<input type="file" accept=".json,application/json" hidden data-ref="file"></label>
        <button class="btn" data-act="clear">清空</button>
        <span class="hint" data-ref="msg"></span>
      </div>
      <div class="rcols">
        <div class="palette">
          <input type="search" placeholder="找招式（名字或 id）" data-ref="search">
          <label class="row hint"><input type="checkbox" data-ref="hide"> 只看還沒分給任何角色的</label>
          <div data-ref="list"></div>
        </div>
        <div class="chars" data-ref="chars"></div>
      </div>`;
    const ref = n => this.root.querySelector(`[data-ref="${n}"]`);
    this.$sel = ref('sel'); this.$list = ref('list'); this.$chars = ref('chars'); this.$msg = ref('msg');
    ref('search').oninput = e => { this.filter = e.target.value.trim().toLowerCase(); this.drawPalette(); };
    ref('hide').onchange = e => { this.hideUsed = e.target.checked; this.drawPalette(); };
    ref('file').onchange = async e => {
      const f = e.target.files[0]; e.target.value = '';
      if (!f) return;
      try { this.fromJSON(JSON.parse(await f.text())); this.note(`已匯入 ${f.name}`); }
      catch (err) { this.note(`匯入失敗：${err.message}`); }
    };
    this.root.querySelector('[data-act="export"]').onclick = () => { this.download(); this.note('已下載 roster.json'); };
    this.root.querySelector('[data-act="copy"]').onclick = async () => {
      try { await navigator.clipboard.writeText(JSON.stringify(this.toJSON(), null, 2)); this.note('已複製'); }
      catch { this.note('瀏覽器不讓複製，改用「匯出 JSON」'); }
    };
    const clear = this.root.querySelector('[data-act="clear"]');
    clear.onclick = () => {   // two presses, so one stray click doesn't wipe the picks
      if (clear.dataset.armed) { this.state = { chars: Array.from({ length: SLOTS }, (_, i) => blank(i)) }; this.changed(); this.note('已清空'); delete clear.dataset.armed; clear.textContent = '清空'; }
      else { clear.dataset.armed = '1'; clear.textContent = '再按一次清空'; setTimeout(() => { delete clear.dataset.armed; clear.textContent = '清空'; }, 3000); }
    };
    this.drawPalette(); this.drawChars();
  }
  note(text){ this.$msg.textContent = text; clearTimeout(this._nt); this._nt = setTimeout(() => this.$msg.textContent = '', 3000); }
  onClose(fn){ this.root.querySelector('[data-act="close"]').onclick = fn; }

  select(m){
    this.sel = m.id;
    this.$sel.innerHTML = `<b>${m.name}</b> <span class="hint">${m.id}</span><br>${this.describe(m)}`;
    if (this.isReady(m.id)) this.preview(m);
    this.root.querySelectorAll('.pitem.on, .chip.on').forEach(e => e.classList.remove('on'));
    this.root.querySelectorAll(`[data-id="${m.id}"]`).forEach(e => e.classList.add('on'));
  }
  // a move's label: level dots, name, its energy cost now
  label(m){
    const lv = [...new Set(m.hits.map(h => h.level))].map(l => `<span class="lv ${l}"></span>`).join('');
    return lv + m.name + (m.cost ? `<span class="hint"> ⚡${m.cost}</span>` : '');
  }
  dragFrom(el, id, from){
    el.draggable = true;
    el.ondragstart = e => { e.dataTransfer.setData('text/plain', JSON.stringify({ id, from })); e.dataTransfer.effectAllowed = from ? 'move' : 'copy'; };
  }
  drawPalette(){
    const groups = new Map();
    for (const m of this.lib.moves) {
      if (this.filter && !m.name.toLowerCase().includes(this.filter) && !m.id.toLowerCase().includes(this.filter)) continue;
      const n = this.uses(m.id);
      if (this.hideUsed && n) continue;
      const k = this.kindName(m.kind);
      if (!groups.has(k)) groups.set(k, []);
      groups.get(k).push([m, n]);
    }
    this.$list.innerHTML = '';
    for (const [k, list] of groups) {
      const g = document.createElement('div'); g.className = 'pgroup';
      g.innerHTML = `<div class="hint">${k}</div>`;
      for (const [m, n] of list) {
        const it = document.createElement('div');
        it.className = 'pitem' + (this.sel === m.id ? ' on' : '') + (this.isReady(m.id) ? '' : ' wait');
        it.dataset.id = m.id;
        it.innerHTML = this.label(m) + (n ? `<span class="cnt" title="已分給 ${n} 個角色">${n}</span>` : '');
        it.title = this.isReady(m.id) ? '點一下看動作，拖到右邊的格子' : '動作還在載入，先可以拖';
        it.onclick = () => this.select(m);
        this.dragFrom(it, m.id, null);
        g.appendChild(it);
      }
      this.$list.appendChild(g);
    }
    if (!groups.size) this.$list.innerHTML = '<div class="hint">沒有符合的招式</div>';
  }
  drawChars(){
    this.$chars.innerHTML = '';
    this.state.chars.forEach((c, i) => {
      const card = document.createElement('div'); card.className = 'card';
      const name = document.createElement('input'); name.className = 'cname'; name.value = c.name;
      name.oninput = () => { c.name = name.value; this.save(); };
      card.appendChild(name);
      const zones = document.createElement('div'); zones.className = 'zones';
      for (const kind of KINDS) {
        const z = document.createElement('div'); z.className = 'zone ' + kind;
        const count = c[kind].length, hint = kind === 'super' ? `（${SUPER_HINT}）` : '';
        z.innerHTML = `<div class="zh">${KIND_LABEL[kind]} <b>${count}</b><span class="hint">${hint}</span></div>`;
        const chips = document.createElement('div'); chips.className = 'chips';
        for (const id of c[kind]) {
          const m = this.lib.move(id); if (!m) continue;
          const chip = document.createElement('span');
          // a move put in the other box than its current energy cost says: marked, so it is
          // remembered to change its cost when the buttons are set up
          const odd = kind === 'super' ? !m.cost : !!m.cost;
          chip.className = 'chip' + (this.sel === id ? ' on' : '') + (odd ? ' odd' : '');
          chip.dataset.id = id;
          chip.title = odd ? (kind === 'super' ? '這招現在不耗能量；排按鍵時再幫它設能量' : '這招現在要耗能量；排按鍵時再改成不耗') : '點一下看動作，拖到別的格子可以換';
          chip.innerHTML = this.label(m) + '<b class="x" title="拿掉">×</b>';
          chip.onclick = e => { if (e.target.classList.contains('x')) { this.take(id, i, kind); this.changed(); } else this.select(m); };
          this.dragFrom(chip, id, { c: i, kind });
          chips.appendChild(chip);
        }
        if (!count) chips.innerHTML = '<span class="hint">拖招式到這裡</span>';
        z.appendChild(chips);
        const add = document.createElement('button'); add.className = 'btn add'; add.textContent = '＋ 加入選取的招';
        add.onclick = () => { if (this.sel) this.put(this.sel, i, kind, null); else this.note('先在左邊點一招'); };
        z.appendChild(add);
        z.ondragover = e => { e.preventDefault(); z.classList.add('over'); };
        z.ondragleave = () => z.classList.remove('over');
        z.ondrop = e => {
          e.preventDefault(); z.classList.remove('over');
          try { const d = JSON.parse(e.dataTransfer.getData('text/plain')); this.put(d.id, i, kind, d.from); } catch { /* not a move */ }
        };
        zones.appendChild(z);
      }
      card.appendChild(zones);
      this.$chars.appendChild(card);
    });
  }
}
