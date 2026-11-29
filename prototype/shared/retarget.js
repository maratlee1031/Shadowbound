// Shared motion code for the browser prototypes: loads FBX/GLB clips and characters from raw_assets/,
// maps any common skeleton to canonical (Mixamo-style) bone names, and retargets a clip onto a character
// in world space. Used by prototype/move_tester; prototype/motion_browser still has its own copy.
import * as THREE from 'three';
import { FBXLoader } from 'three/addons/loaders/FBXLoader.js';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import * as SkeletonUtils from 'three/addons/utils/SkeletonUtils.js';

export const RAW = new URL('../../raw_assets/', import.meta.url).href;
export const MANNEQUIN = 'characters/KinemIQ_Mannequin.fbx';
export const UP = new THREE.Vector3(0, 1, 0);
export const clamp = (x, a, b) => Math.max(a, Math.min(b, x));

// ---------- loading ----------
// Textures are never shown (every model gets our own material), so image requests get a 1-pixel stand-in.
const PIXEL = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNkYAAAAAYAAjCB0C8AAAAASUVORK5CYII=';
const manager = new THREE.LoadingManager();
manager.setURLModifier(u => /\.(png|jpe?g|tga|bmp|psd|tiff?|dds|exr|webp|gif)(\?.*)?$/i.test(u) ? PIXEL : u);
let fbxLoader = null;
const gltfLoader = new GLTFLoader(manager);
// FBXLoader gives up on the whole file when one animation track is empty (e.g. skeletonLord.fbx);
// this copy skips the broken animation and still returns the model.
async function tolerantFBXLoader(){
  const BASE = 'https://cdn.jsdelivr.net/npm/three@0.160.0/examples/jsm/';
  try {
    let src = await (await fetch(BASE + 'loaders/FBXLoader.js')).text();
    const hook = 'const animations = new AnimationParser().parse();';
    if (!src.includes(hook)) return new FBXLoader(manager);
    src = src.replace(hook, "let animations; try { animations = new AnimationParser().parse(); } catch (e) { console.warn('FBXLoader: skipped a broken animation:', e.message); animations = []; }")
             .replace(/from '\.\.\/([^']+)'/g, (m, p) => `from '${BASE}${p}'`);
    const mod = await import(URL.createObjectURL(new Blob([src], { type: 'text/javascript' })));
    return new mod.FBXLoader(manager);
  } catch (e) { console.warn('tolerant FBXLoader unavailable', e); return new FBXLoader(manager); }
}
const encPath = p => p.split('/').map(encodeURIComponent).join('/');
const fileCache = new Map();
// Loads raw_assets/<path> once; FBX or glTF/GLB, both come back as a group with .animations.
// Callers that pose the result must clone it (SkeletonUtils.clone) or use it as a Source only once.
export function loadAsset(path){
  if (!fileCache.has(path)) fileCache.set(path, (async () => {
    fbxLoader ??= await tolerantFBXLoader();
    const url = RAW + encPath(path);
    if (/\.(glb|gltf)$/i.test(path)) { const g = await gltfLoader.loadAsync(url); g.scene.animations = g.animations; return g.scene; }
    return fbxLoader.loadAsync(url);
  })());
  return fileCache.get(path);
}

// ---------- bone names: Mixamo / HumanIK, UE-style (KinemIQ), Rokoko Studio, 3ds Max Biped / CAT ----------
const UE = { pelvis:'Hips', spine_01:'Spine', spine_02:'Spine1', spine_03:'Spine2', neck_01:'Neck', Head:'Head', head:'Head', head_leaf:'HeadTop_End' };
const UE_LIMB = { clavicle:'Shoulder', upperarm:'Arm', lowerarm:'ForeArm', hand:'Hand', thigh:'UpLeg', calf:'Leg', foot:'Foot', ball:'ToeBase', ball_leaf:'Toe_End' };
const RK = { LeftThigh:'LeftUpLeg', RightThigh:'RightUpLeg', LeftShin:'LeftLeg', RightShin:'RightLeg', LeftToe:'LeftToeBase', RightToe:'RightToeBase',
  Spine1:'Spine', Spine2:'Spine1', Spine3:'Spine1b', Spine4:'Spine2' };
const FINGER = ['', 'Thumb', 'Index', 'Middle', 'Ring', 'Pinky'];
function dialectOf(names){
  if (names.has('pelvis')) return 'ue';
  if (names.has('LeftThigh')) return 'rokoko';
  const list = [...names];
  if (list.some(n => /Bip0*1_?Pelvis$/.test(n))) return 'biped';
  if (list.some(n => /[LR]Thigh$/.test(n)) && list.some(n => /[LR]Upperarm$/.test(n))) return 'cat';
  return 'mixamo';
}
const SIDE = s => s === 'L' ? 'Left' : 'Right';
const BIPED = { Pelvis:'Hips', Spine:'Spine', Spine1:'Spine1', Spine2:'Spine2', Neck:'Neck', Head:'Head', HeadNub:'HeadTop_End' };
const BIPED_LIMB = { Clavicle:'Shoulder', UpperArm:'Arm', Forearm:'ForeArm', Hand:'Hand', Thigh:'UpLeg', Calf:'Leg', Foot:'Foot', Toe0:'ToeBase' };
const CAT = { Pelvis:'Hips', Spine1:'Spine', Spine2:'Spine1', Ribcage:'Spine2', Neck1:'Neck', Head:'Head' };
const CAT_LIMB = { Collarbone:'Shoulder', Upperarm:'Arm', Forearm1:'ForeArm', Palm:'Hand', Thigh:'UpLeg', Calf:'Leg', Foot:'Foot' };
function canon(n, dialect){
  n = n.replace(/^.*mixamorig:?/, '').replace(/^.*Character\d*_/, '');
  if (dialect === 'ue') {
    if (UE[n]) return UE[n];
    let m = n.match(/^(clavicle|upperarm|lowerarm|hand|thigh|calf|foot|ball_leaf|ball)_([lr])$/);
    if (m) return (m[2] === 'l' ? 'Left' : 'Right') + UE_LIMB[m[1]];
    m = n.match(/^(thumb|index|middle|ring|pinky)_0(\d)(?:_leaf)?_([lr])$/);
    if (m) return (m[3] === 'l' ? 'Left' : 'Right') + 'Hand' + m[1][0].toUpperCase() + m[1].slice(1) + m[2];
  }
  if (dialect === 'rokoko') {
    if (RK[n]) return RK[n];
    const m = n.match(/^(Left|Right)Finger(\d)(Metacarpal|Proximal|Medial|Distal)$/);
    if (m) {
      const f = +m[2], seg = f === 1 ? { Metacarpal:1, Proximal:2, Distal:3 }[m[3]] : { Proximal:1, Medial:2, Distal:3 }[m[3]];
      return seg ? m[1] + 'Hand' + FINGER[f] + seg : n + '_meta';
    }
  }
  if (dialect === 'biped') {
    const r = (n.match(/Bip0*1_?(.*)$/) || [])[1];
    if (r !== undefined) {
      if (BIPED[r]) return BIPED[r];
      let k = r.match(/^([LR])_(Clavicle|UpperArm|Forearm|Hand|Thigh|Calf|Foot|Toe0)$/);
      if (k) return SIDE(k[1]) + BIPED_LIMB[k[2]];
      k = r.match(/^([LR])_Finger([0-4])([12]?)$/);
      if (k) return SIDE(k[1]) + 'Hand' + FINGER[+k[2] + 1] + (k[3] ? +k[3] + 1 : 1);
      return '_' + n;
    }
  }
  if (dialect === 'cat') {
    let k = n.match(/(Pelvis|Spine1|Spine2|Ribcage|Neck1|Head)$/);
    if (k) return CAT[k[1]];
    k = n.match(/([LR])(Collarbone|Upperarm|Forearm1|Palm|Thigh|Calf|Foot)$/);
    if (k) return SIDE(k[1]) + CAT_LIMB[k[2]];
    k = n.match(/([LR])Digit([1-5])([1-3])$/);
    if (k) return SIDE(k[1]) + 'Hand' + FINGER[+k[2]] + k[3];
    return '_' + n;
  }
  const s = n.match(/(Hips|Spine[12]?|Neck|HeadTop_End|Head|(?:Left|Right)(?:Shoulder|ForeArm|Arm|UpLeg|Leg|Foot|ToeBase|Toe_End|Hand(?:Thumb|Index|Middle|Ring|Pinky)[1-4]|Hand))$/);
  return s ? s[1] : n;
}
const KEY_BONES = ['Hips','LeftUpLeg','RightUpLeg','LeftLeg','LeftFoot','LeftArm','LeftForeArm','LeftHand','RightHand'];
export function canonMap(root){
  const bones = []; root.traverse(o => { if (o.isBone) bones.push(o); });
  const dialect = dialectOf(new Set(bones.map(b => b.name)));
  const map = new Map(bones.map(b => [b, canon(b.name, dialect)]));
  for (const [b, c] of map) {   // a "finger" must sit under that side's hand (CAT names toes and fingers alike)
    const f = c.match(/^(Left|Right)Hand(Thumb|Index|Middle|Ring|Pinky)\d$/);
    if (!f) continue;
    let p = b.parent; while (p && map.get(p) !== f[1] + 'Hand') p = p.parent;
    if (!p) map.set(b, '_' + b.name);
  }
  const have = new Set(map.values());
  if (KEY_BONES.every(c => have.has(c))) return { map: followTwists(map), dialect };
  return { map: followTwists(structuralMap(bones)), dialect: 'custom' };
}
// twist bones copy their limb's rotation ("@LeftArm"), otherwise sleeves stay behind and stretch
function followTwists(map){
  for (const [b, c] of map) {
    if (!c.startsWith('_') || !/twist/i.test(b.name)) continue;
    const n = b.name.replace(/^.*Bip0*1_?/, '').toLowerCase();
    const side = /(^|[_\s.])l([_\s.]|$)|^l(?=[a-z])|left|_l$/.test(n) ? 'Left' : /(^|[_\s.])r([_\s.]|$)|^r(?=[a-z])|right|_r$/.test(n) ? 'Right' : null;
    const limb = /up.?arm|upperarm/.test(n) ? 'Arm' : /fore|lowerarm/.test(n) ? 'ForeArm' : /thigh/.test(n) ? 'UpLeg' : /calf/.test(n) ? 'Leg' : null;
    if (side && limb) map.set(b, '@' + side + limb);
  }
  return map;
}
// custom rigs: find wrists and ankles by name, then walk up the hierarchy
function structuralMap(bones){
  const m = new Map(), low = b => b.name.toLowerCase().replace(/^.*[:|]/, '').replace(/^.*jnt_/, '');
  const sideOf = b => { const n = low(b);
    if (/(^|[_\s.-])(l|left)([_\s.-]|$)|^left/.test(n)) return 'Left';
    if (/(^|[_\s.-])(r|right)([_\s.-]|$)|^right/.test(n)) return 'Right';
    return null; };
  const find = (re, S) => bones.find(b => re.test(low(b)) && sideOf(b) === S);
  const isB = o => o && o.isBone;
  for (const S of ['Left','Right']) {
    const hand = find(/wrist|hand$|^hand|_hand_/, S);
    if (hand) {
      m.set(hand, S+'Hand');
      const fa = hand.parent; if (isB(fa)) { m.set(fa, S+'ForeArm'); const a = fa.parent;
        if (isB(a)) { m.set(a, S+'Arm'); const sh = a.parent; if (isB(sh) && sideOf(sh) === S) m.set(sh, S+'Shoulder'); } }
      hand.traverse(o => {
        if (!o.isBone || o === hand) return;
        const n = low(o), d = n.match(/(\d)(?!.*\d)/);
        const f = /thumb/.test(n) ? 'Thumb' : /index|point/.test(n) ? 'Index' : /mid/.test(n) ? 'Middle' : /ring/.test(n) ? 'Ring' : /pink|little|rittre|small/.test(n) ? 'Pinky' : null;
        if (f && d) m.set(o, S+'Hand'+f+d[1]);
      });
    }
    const foot = find(/ankle|ankre/, S) || find(/foot/, S);
    if (foot) {
      m.set(foot, S+'Foot');
      const lg = foot.parent; if (isB(lg)) { m.set(lg, S+'Leg'); if (isB(lg.parent)) m.set(lg.parent, S+'UpLeg'); }
      const toe = foot.children.find(isB); if (toe) m.set(toe, S+'ToeBase');
    }
  }
  const byC = c => [...m].find(([, v]) => v === c)?.[0];
  const hips = byC('LeftUpLeg')?.parent; if (isB(hips)) m.set(hips, 'Hips');
  const top = byC('LeftShoulder') || byC('LeftArm'), chain = [];
  for (let p = top?.parent; isB(p) && p !== hips; p = p.parent) chain.unshift(p);
  if (chain.length) { m.set(chain.at(-1), 'Spine2'); if (chain.length >= 2) m.set(chain[0], 'Spine'); if (chain.length >= 3) m.set(chain[1], 'Spine1'); }
  const head = bones.find(b => /(^|_)head$/.test(low(b)));
  if (head) {
    m.set(head, 'Head');
    if (isB(head.parent) && !m.has(head.parent)) m.set(head.parent, 'Neck');
    const tip = head.children.find(c => isB(c) && /head.?top|top.?head|end$/.test(low(c))); if (tip) m.set(tip, 'HeadTop_End');
  }
  for (const b of bones) if (!m.has(b)) m.set(b, '_' + b.name);
  return m;
}
// (Head has no entry: its end bone points differently on every skeleton, so it can't be aligned)
const CHILD = { Spine:'Spine1', Spine1:'Spine2', Spine2:'Neck', Neck:'Head' };
for (const S of ['Left','Right']) {
  Object.assign(CHILD, { [S+'Shoulder']:S+'Arm', [S+'Arm']:S+'ForeArm', [S+'ForeArm']:S+'Hand', [S+'Hand']:S+'HandMiddle1',
    [S+'UpLeg']:S+'Leg', [S+'Leg']:S+'Foot', [S+'Foot']:S+'ToeBase' });
  for (const f of FINGER.slice(1)) for (let i = 1; i <= 3; i++) CHILD[S+'Hand'+f+i] = S+'Hand'+f+(i+1);
}
export const ang = v => Math.atan2(-v.z, v.x);           // yaw of a horizontal direction (0 = +X)
export const wrap = a => Math.atan2(Math.sin(a), Math.cos(a));
const yawQ = phi => new THREE.Quaternion().setFromAxisAngle(UP, phi);
function facingOf(P){ const r = P.RightUpLeg.clone().sub(P.LeftUpLeg); r.y = 0; return new THREE.Vector3().crossVectors(UP, r).normalize(); }

function skinnedMeshes(g){
  const list = []; g.traverse(o => { if (o.isSkinnedMesh) list.push(o); });
  return list.sort((a, b) => b.skeleton.bones.length - a.skeleton.bones.length);
}
function bindRest(g, cmap){
  g.updateMatrixWorld(true);
  const q = {}, p = {};
  skinnedMeshes(g).forEach(o => {
    o.skeleton.bones.forEach((b, i) => {
      const c = cmap.get(b) ?? b.name; if (q[c]) return;
      const M = o.matrixWorld.clone().multiply(o.skeleton.boneInverses[i].clone().invert());
      const pp = new THREE.Vector3(), qq = new THREE.Quaternion(); M.decompose(pp, qq, new THREE.Vector3());
      q[c] = qq; p[c] = pp;
    });
  });
  return { q, p };
}
let kqRest = null;   // KinemIQ clips have no skin: their bind pose comes from the mannequin
// two rest poses of the same kind of skeleton in the same units (leg lengths within 30%)
function sameScale(a, b){
  const leg = P => P.LeftUpLeg && P.LeftLeg && P.LeftFoot ? P.LeftUpLeg.distanceTo(P.LeftLeg) + P.LeftLeg.distanceTo(P.LeftFoot) : 0;
  const r = leg(a) / leg(b);
  return r > 0.7 && r < 1.3;
}
export async function initMannequin(){
  const man = await loadAsset(MANNEQUIN);
  kqRest = bindRest(man, canonMap(man).map);
  return man;
}

// ---------- a motion clip ----------
export class Source {
  constructor(group){
    this.group = group;
    const cm = canonMap(group);
    this.dialect = cm.dialect;
    this.clip = group.animations.slice().sort((a, b) => b.duration - a.duration)[0];
    if (!this.clip || this.clip.duration < 0.05) throw new Error('檔案裡沒有動畫');
    this.duration = this.clip.duration;
    this.mixer = new THREE.AnimationMixer(group);
    this.mixer.clipAction(this.clip).play();
    group.updateMatrixWorld(true);
    // Unreal exports stand along +Z: turn the whole skeleton so it stands along +Y like the others
    // (the bones still hold the file's reference pose here: the mixer hasn't run yet)
    const bone = c => { for (const [o, n] of cm.map) if (n === c) return o; return null; };
    const hb = bone('Hips'), nb = bone('Neck') ?? bone('Head');
    // KinemIQ clips (no skin, in metres) take the mannequin's rest pose below and already stand
    // along +Y; their bones hold the first frame here, which may be lying on the floor (a get-up)
    const P0 = {}; for (const c of ['LeftUpLeg', 'LeftLeg', 'LeftFoot']) { const o = bone(c); if (o) P0[c] = o.getWorldPosition(new THREE.Vector3()); }
    const kinemiq = this.dialect === 'ue' && !!kqRest && sameScale(P0, kqRest.p);
    if (hb && nb && !kinemiq) {
      const up = nb.getWorldPosition(new THREE.Vector3()).sub(hb.getWorldPosition(new THREE.Vector3()));
      if (Math.abs(up.z) > 2 * Math.abs(up.y)) { group.rotation.x += up.z > 0 ? -Math.PI / 2 : Math.PI / 2; group.updateMatrixWorld(true); }
    }
    this.b = {}; this.restQ = {}; this.restP = {};
    group.traverse(o => {
      if (!o.isBone) return;
      const c = cm.map.get(o); if (c in this.b) return;
      this.b[c] = o;
      this.restQ[c] = o.getWorldQuaternion(new THREE.Quaternion());
      this.restP[c] = o.getWorldPosition(new THREE.Vector3());
    });
    let rest = bindRest(group, cm.map);
    // KinemIQ clips have no skin: their bind pose comes from the mannequin. Other skeletons without
    // a skin (an Unreal export without its preview mesh) keep the reference pose of the file itself,
    // which is also the only one in the right units (Unreal works in centimetres).
    if (!Object.keys(rest.q).length && this.dialect === 'ue' && kqRest && sameScale(this.restP, kqRest.p)) rest = kqRest;
    for (const c in this.b) if (rest.q[c]) { this.restQ[c] = rest.q[c]; this.restP[c] = rest.p[c]; }
    for (const need of ['Hips','LeftUpLeg','RightUpLeg','LeftLeg','LeftFoot','LeftHand','RightHand'])
      if (!this.b[need]) throw new Error('認不出骨架（缺 ' + need + '）');
    const P = this.restP;
    this.leg = P.LeftUpLeg.distanceTo(P.LeftLeg) + P.LeftLeg.distanceTo(P.LeftFoot);
    this.H = this.leg / 0.49;
    this.ankle = (P.LeftFoot.y + (P.RightFoot || P.LeftFoot).y) / 2;
    this.t = -1;
    this.at(0);
    this.origin = this.wp('Hips'); this.origin.y = 0;
    this.facing = facingOf({ LeftUpLeg: this.wp('LeftUpLeg'), RightUpLeg: this.wp('RightUpLeg') });
  }
  at(t){
    t = clamp(t, 0, this.duration - 1e-4);
    if (t !== this.t) { this.mixer.setTime(t); this.group.updateMatrixWorld(true); this.t = t; }
    return this;
  }
  wq(c, out = new THREE.Quaternion()){ return this.b[c].getWorldQuaternion(out); }
  wp(c, out = new THREE.Vector3()){ return this.b[c].getWorldPosition(out); }
  // facing (horizontal unit vector) at time t
  facingAt(t){ this.at(t); return facingOf({ LeftUpLeg: this.wp('LeftUpLeg'), RightUpLeg: this.wp('RightUpLeg') }); }
}
const sourceCache = new Map();
// one Source per file (each owns its own copy of the skeleton)
export function loadSource(path){
  if (!sourceCache.has(path)) sourceCache.set(path, loadAsset(path).then(g => {
    const c = SkeletonUtils.clone(g); c.animations = g.animations;   // the template stays untouched
    return new Source(c);
  }));
  return sourceCache.get(path);
}

// ---------- a character ----------
export function shadedMaterial(color = 0xd8b89a){ return new THREE.MeshStandardMaterial({ color, roughness: 0.65, metalness: 0.05 }); }
export function silhouetteMaterial(){
  const m = new THREE.MeshStandardMaterial({ color: 0x000000, roughness: 1, metalness: 0 });
  m.onBeforeCompile = sh => {
    sh.fragmentShader = sh.fragmentShader.replace('#include <dithering_fragment>', `
      float edge = pow(1.0 - abs(normal.z), 3.0);
      float sun = smoothstep(-0.05, 0.75, dot(normalize(normal.xy + 1e-5), normalize(vec2(0.6, 0.5))));
      gl_FragColor = vec4(mix(vec3(0.024,0.02,0.03), vec3(1.0,0.72,0.45), clamp(edge*sun, 0.0, 1.0)), 1.0);
      #include <dithering_fragment>`);
  };
  return m;
}
const WEAPON = /sword|blade|scabbard|katana|weapon|gun|pistol|rifle|knife|dagger|axe|spear|shield/i;
function hasBoneAncestor(o){ for (let p = o.parent; p; p = p.parent) if (p.isBone) return true; return false; }
const triCount = o => (o.geometry.index ? o.geometry.index.count : o.geometry.attributes.position.count) / 3;
function heldProp(o, map){
  let bone = null;
  if (o.isSkinnedMesh) {
    const si = o.geometry.attributes.skinIndex, sw = o.geometry.attributes.skinWeight, step = Math.max(1, (si.count / 300) | 0);
    let only = -1;
    for (let i = 0; i < si.count; i += step) {
      let best = 0, bi = 0;
      for (let k = 0; k < 4; k++) { const w = sw.getComponent(i, k); if (w > best) { best = w; bi = si.getComponent(i, k); } }
      if (only < 0) only = bi; else if (bi !== only) return false;
    }
    bone = o.skeleton.bones[only];
  } else {
    for (let p = o.parent; p; p = p.parent) if (p.isBone) { bone = p; break; }
  }
  for (let p = bone; p && p.isBone; p = p.parent) if (/^@?(Left|Right)(Hand|ForeArm)/.test(map.get(p) || '')) return true;
  return false;
}
export function makeRig(tpl, mat){
  const root = SkeletonUtils.clone(tpl);
  const cm = canonMap(root);
  const meshes = []; root.traverse(o => { if (o.isMesh) meshes.push(o); });
  const body = meshes.reduce((a, b) => triCount(b) > triCount(a) ? b : a, meshes[0]);
  for (const o of meshes) {
    o.material = mat; o.frustumCulled = false;
    if (o === body) continue;
    if (WEAPON.test(o.name) || (!o.isSkinnedMesh && !hasBoneAncestor(o)) || heldProp(o, cm.map)) o.visible = false;
  }
  const [main, ...attached] = skinnedMeshes(root);
  if (main) main.skeleton.pose();
  root.updateMatrixWorld(true);
  for (const m of attached) m.bind(m.skeleton, m.matrixWorld.clone());
  const b = {}, order = [], restQ = new Map(), restP = {}, cn = new Map();
  root.traverse(o => {
    if (!o.isBone) return;
    const c = cm.map.get(o); cn.set(o, c);
    order.push(o); restQ.set(o, o.getWorldQuaternion(new THREE.Quaternion()));
    if (!(c in b)) { b[c] = o; restP[c] = o.getWorldPosition(new THREE.Vector3()); }
  });
  const leg = restP.LeftUpLeg.distanceTo(restP.LeftLeg) + restP.LeftLeg.distanceTo(restP.LeftFoot);
  let low = Infinity; const v = new THREE.Vector3();
  for (const o of meshes) {
    if (!o.visible || !o.isSkinnedMesh) continue;
    const pos = o.geometry.attributes.position, step = Math.max(1, (pos.count / 6000) | 0);
    for (let i = 0; i < pos.count; i += step) { v.fromBufferAttribute(pos, i); o.applyBoneTransform(i, v); v.applyMatrix4(o.matrixWorld); if (v.y < low) low = v.y; }
  }
  const ankle = (restP.LeftFoot.y + restP.RightFoot.y) / 2;
  const sole = isFinite(low) ? ankle - low : 0;
  const rig = { root, b, order, restQ, restP, cn, leg, H: leg / 0.49, sole, align: new Map(), ground: new Map(),
    // the driven bones, for capturing and blending poses
    driven: order.filter(o => { const c = cn.get(o); return c && (c[0] === '@' || b[c] === o); }) };
  rig.hipsBone = b.Hips;
  return rig;
}
function restAlign(rig, src){
  if (rig.align.has(src)) return rig.align.get(src);
  const F = yawQ(wrap(ang(facingOf(src.restP)) - ang(facingOf(rig.restP))));
  const M = {};
  for (const c in rig.b) {
    const ch = CHILD[c], D = new THREE.Quaternion();
    if (ch && rig.restP[ch] && src.restP[c] && src.restP[ch]) {
      const dt = rig.restP[ch].clone().sub(rig.restP[c]).applyQuaternion(F);
      const ds = src.restP[ch].clone().sub(src.restP[c]);
      if (dt.lengthSq() > 1e-10 && ds.lengthSq() > 1e-10) D.setFromUnitVectors(dt.normalize(), ds.normalize());
    }
    M[c] = D.multiply(F);
  }
  rig.align.set(src, M);
  return M;
}
const _lv = new THREE.Vector3();
export function lowestPoint(rig, maxVerts = 1500){
  let low = Infinity;
  rig.root.traverse(o => {
    if (!o.isSkinnedMesh || !o.visible) return;
    const pos = o.geometry.attributes.position, step = Math.max(1, (pos.count / maxVerts) | 0);
    for (let i = 0; i < pos.count; i += step) { _lv.fromBufferAttribute(pos, i); o.applyBoneTransform(i, _lv); _lv.applyMatrix4(o.matrixWorld); if (_lv.y < low) low = _lv.y; }
  });
  return low;
}
// A fixed sample of skin vertices with the bone that moves each one most (for contact tests).
export function skinSamples(rig, perMesh = 3000){
  if (rig._samples) return rig._samples;
  const list = [];
  rig.root.traverse(o => {
    if (!o.isSkinnedMesh || !o.visible) return;
    const g = o.geometry.attributes, step = Math.max(1, (g.position.count / perMesh) | 0);
    for (let i = 0; i < g.position.count; i += step) {
      let best = 0, bi = 0;
      for (let k = 0; k < 4; k++) { const w = g.skinWeight.getComponent(i, k); if (w > best) { best = w; bi = g.skinIndex.getComponent(i, k); } }
      list.push({ o, i, bone: o.skeleton.bones[bi] });
    }
  });
  return rig._samples = list;
}
export function samplePos(s, out = new THREE.Vector3()){
  out.fromBufferAttribute(s.o.geometry.attributes.position, s.i);
  s.o.applyBoneTransform(s.i, out);
  return out.applyMatrix4(s.o.matrixWorld);
}
export function subtree(bone){ const set = new Set(); bone?.traverse(o => { if (o.isBone) set.add(o); }); return set; }

// Per character x clip window: sample it and put the lowest point it ever reaches on y = 0.
export function groundOffset(rig, src, t0 = 0, t1 = src.duration){
  const key = src.clip.uuid + '|' + t0.toFixed(3) + '|' + t1.toFixed(3);
  if (rig.ground.has(key)) return rig.ground.get(key);
  const lows = [];
  const n = Math.min(40, Math.max(16, Math.ceil((t1 - t0) * 8)));
  for (let i = 0; i <= n; i++) { poseRaw(rig, src, t0 + (t1 - t0) * i / n, NO_PLACE, 0); lows.push(lowestPoint(rig, 4000)); }
  const low = Math.min(...lows);
  const off = isFinite(low) ? -low : 0;
  rig.ground.set(key, off);
  return off;
}
const NO_PLACE = { yaw: 0, x: 0, z: 0, ox: null };
const _pq = new THREE.Quaternion(), _v = new THREE.Vector3(), _s = new THREE.Vector3(), _q = new THREE.Quaternion(), _inv = new THREE.Quaternion(), _yq = new THREE.Quaternion();
const _n = new THREE.Vector3();
// Left <-> Right, for playing a clip mirrored (e.g. a head snapping to the other side)
export const mirrorName = c => c.replace(/^(@?)(Left|Right)/, (m, a, s) => a + (s === 'Left' ? 'Right' : 'Left'));
// the clip's left-right axis: mirroring reflects across the plane through the hips with this normal
export function lateralAxis(src){
  src._lat ??= (() => { const f = facingOf(src.restP); return new THREE.Vector3(f.z, 0, -f.x).normalize(); })();
  return src._lat;
}
// reflect a rotation across the plane with unit normal n: same angle, axis reflected, sense reversed
function reflectQ(q, n){
  const d = q.x * n.x + q.y * n.y + q.z * n.z;
  q.set(-(q.x - 2 * d * n.x), -(q.y - 2 * d * n.y), -(q.z - 2 * d * n.z), q.w);
  return q;
}
/**
 * World-space retarget of `src` at time t onto `rig`.
 * place.yaw  — extra rotation about +Y applied to the whole pose
 * place.x/z  — where the clip's origin (place.ox/oz, default src.origin) lands
 * place.lockZ   — keep the hips on the line z = place.z (2D fighting line)
 * place.inPlace — hips stay at (place.x, place.z); only the height moves
 * place.mirror  — play the clip mirrored left <-> right
 * Returns the hips' world position.
 */
export function poseRaw(rig, src, t, place, yOff){
  src.at(t);
  const M = restAlign(rig, src), k = rig.leg / src.leg, mirror = !!place.mirror;
  _yq.setFromAxisAngle(UP, place.yaw || 0);
  const h = src.wp('Hips');
  const ox = place.ox ?? src.origin.x, oz = place.oz ?? src.origin.z;
  if (mirror) {   // reflect the hips across the plane through the clip origin
    const n = lateralAxis(src), d = (h.x - ox) * n.x + (h.z - oz) * n.z;
    h.x -= 2 * d * n.x; h.z -= 2 * d * n.z;
    _n.copy(n);
  }
  const hips = new THREE.Vector3((h.x - ox) * k, h.y * k + rig.sole - src.ankle * k + yOff, (h.z - oz) * k).applyQuaternion(_yq);
  hips.x += place.x || 0; hips.z += place.z || 0;
  if (place.lockZ) hips.z = place.z || 0;
  if (place.inPlace) { hips.x = place.x || 0; hips.z = place.z || 0; }
  for (const bone of rig.order) {
    let c = rig.cn.get(bone);
    const follower = c && c[0] === '@';
    if (follower) c = c.slice(1);
    const sc = mirror ? mirrorName(c) : c;   // source bone that drives c
    if ((follower || rig.b[c] === bone) && src.b[sc] && src.restQ[sc] && M[c]) {
      src.wq(sc, _q).multiply(_inv.copy(src.restQ[sc]).invert());
      if (mirror) reflectQ(_q, _n);
      _q.multiply(M[c]).multiply(rig.restQ.get(bone));
      _q.premultiply(_yq);
      bone.parent.matrixWorld.decompose(_v, _pq, _s);
      bone.quaternion.copy(_pq.invert().multiply(_q));
      if (c === 'Hips') bone.position.copy(bone.parent.worldToLocal(hips.clone()));
    }
    bone.updateMatrix(); bone.matrixWorld.multiplyMatrices(bone.parent.matrixWorld, bone.matrix);
  }
  rig.root.updateMatrixWorld(true);
  return hips;
}

// ---------- poses as data: capture, blend, apply ----------
// A pose is the local rotation of every driven bone plus the hips' local position.
export function capturePose(rig, out){
  out ??= { q: rig.driven.map(() => new THREE.Quaternion()), hips: new THREE.Vector3() };
  rig.driven.forEach((b, i) => out.q[i].copy(b.quaternion));
  out.hips.copy(rig.hipsBone.position);
  return out;
}
export function blendPose(a, b, w, out){
  out ??= { q: a.q.map(() => new THREE.Quaternion()), hips: new THREE.Vector3() };
  for (let i = 0; i < a.q.length; i++) out.q[i].slerpQuaternions(a.q[i], b.q[i], w);
  out.hips.lerpVectors(a.hips, b.hips, w);
  return out;
}
export function applyPose(rig, p){
  rig.driven.forEach((b, i) => b.quaternion.copy(p.q[i]));
  rig.hipsBone.position.copy(p.hips);
  rig.root.updateMatrixWorld(true);
}
