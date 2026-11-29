// Hitboxes and hurtboxes as capsules on the skeleton (sizes in body heights).
// A strike connects only when one of the attacker's hitbox capsules actually touches one of the
// defender's hurtbox capsules, so a hit is never registered before the bodies meet.
import * as THREE from 'three';
import { bladeCapsule } from './weapons.js';

// [from bone, to bone, radius, (optional) extend the far end by this fraction of the segment]
const HURT = [
  ['Head', 'HeadTop_End', 0.062, 0],      // head (falls back to a sphere when there is no head-top bone)
  ['Neck', 'Head', 0.04, 0],
  ['Spine2', 'Neck', 0.09, 0],            // chest
  ['Spine', 'Spine2', 0.085, 0],          // belly
  ['Hips', 'Spine', 0.085, 0],            // pelvis
];
// Forearms and hands are left out on purpose: a guard held in front of the face would otherwise
// "take" every punch before it reaches the head, and the head would snap back without being touched.
for (const S of ['Left', 'Right']) HURT.push(
  [S + 'UpLeg', S + 'Leg', 0.055, 0], [S + 'Leg', S + 'Foot', 0.042, 0], [S + 'Foot', S + 'ToeBase', 0.03, 0.6],
  [S + 'Arm', S + 'ForeArm', 0.038, 0],
);
// the parts of a limb that strike: [from, to, radius, extend, start] (start: begin this far along the segment)
// "Weapon": the blade of the weapon `blade` (a "weapons" entry) held in its hand
export function strikeCapsules(limb, blade){
  // a weapon: its blade, and the fist that holds it (at close range the fist lands first, and a
  // dagger held in reverse strikes with the fist and the blade together)
  if (limb === 'Weapon') return blade ? [rig => bladeCapsule(rig, blade), ...strikeCapsules(blade.hand ?? 'RightHand')] : [];
  const m = /^(Left|Right)(Hand|Foot|Leg|ForeArm)$/.exec(limb || 'RightHand');
  const S = m ? m[1] : 'Right', part = m ? m[2] : 'Hand';
  if (part === 'Hand') return [[S + 'ForeArm', S + 'Hand', 0.04, 0.55, 0.45]];        // fist and wrist
  if (part === 'ForeArm') return [[S + 'Arm', S + 'ForeArm', 0.045, 0.15, 0.6]];      // elbow
  if (part === 'Leg') return [[S + 'UpLeg', S + 'Leg', 0.06, 0.1, 0.55]];             // knee
  return [[S + 'Leg', S + 'Foot', 0.045, 0, 0.35], [S + 'Foot', S + 'ToeBase', 0.035, 0.6, 0]];   // shin and foot
}

const _a = new THREE.Vector3(), _b = new THREE.Vector3(), _d = new THREE.Vector3();
// Resolve capsule definitions to world-space segments on a posed rig. (A definition can also be a
// function of the rig returning the capsule, e.g. a weapon's blade.)
export function capsules(rig, defs){
  const out = [];
  for (const def of defs) {
    if (typeof def === 'function') { const c = def(rig); if (c) out.push(c); continue; }
    const [fa, fb, r, ext = 0, start = 0] = def;
    const A = rig.b[fa]; if (!A) continue;
    const B = rig.b[fb] && rig.b[fb] !== A ? rig.b[fb] : null;
    A.getWorldPosition(_a);
    if (B) B.getWorldPosition(_b);
    else if (fa === 'Head') { _b.copy(_a).y += 0.09 * rig.H; }                 // no head-top bone: point up
    else { const p = A.parent?.isBone ? A.parent : null; if (!p) continue; p.getWorldPosition(_d); _b.copy(_a).add(_a.clone().sub(_d).multiplyScalar(0.6)); }
    _d.subVectors(_b, _a);
    const a = _a.clone().addScaledVector(_d, start), b = _b.clone().addScaledVector(_d, ext);
    out.push({ a, b, r: r * rig.H, name: fa });
  }
  return out;
}
export const hurtCapsules = rig => capsules(rig, HURT);

// closest points between segments p1-q1 and p2-q2 (either may be a single point)
// (Ericson, Real-Time Collision Detection, 5.1.9)
const _u = new THREE.Vector3(), _v = new THREE.Vector3(), _w = new THREE.Vector3(), _c1 = new THREE.Vector3(), _c2 = new THREE.Vector3();
const clamp01 = x => x < 0 ? 0 : x > 1 ? 1 : x, EPS = 1e-12;
export function segmentDistance(p1, q1, p2, q2){
  _u.subVectors(q1, p1); _v.subVectors(q2, p2); _w.subVectors(p1, p2);
  const a = _u.dot(_u), e = _v.dot(_v), f = _v.dot(_w);
  let s = 0, t = 0;
  if (a <= EPS && e <= EPS) { s = t = 0; }
  else if (a <= EPS) { t = clamp01(f / e); }
  else {
    const c = _u.dot(_w);
    if (e <= EPS) { s = clamp01(-c / a); }
    else {
      const b = _u.dot(_v), denom = a * e - b * b;
      s = denom > EPS * a * e ? clamp01((b * f - c * e) / denom) : 0;   // parallel: any s will do
      t = (b * s + f) / e;
      if (t < 0) { t = 0; s = clamp01(-c / a); }
      else if (t > 1) { t = 1; s = clamp01((b - c) / a); }
    }
  }
  _c1.copy(p1).addScaledVector(_u, s); _c2.copy(p2).addScaledVector(_v, t);
  return { dist: _c1.distanceTo(_c2), point: _c1.clone().lerp(_c2, 0.5), from: _c1.clone(), to: _c2.clone() };
}
// ----- solid bodies: contact between two bodies in a throw -----
// The gameplay capsules above are deliberately thin. Two bodies pressed together (a throw) need
// the real thickness instead: armour and muscle stand well out of them. So the same parts are
// measured once per character on its skin: the radius is a percentile of how far the skin of the
// bones it covers lies from the segment (the torso uses the median, since it is wider than deep).
// [from, to, bones whose skin it covers, percentile, fallback radius, (optional) inset]
// inset: the far end is pulled in by the radius, so the rounded cap ends at the bone instead of
// past it (the chest would otherwise reach up to the chin, the head a hand above the scalp).
const SOLID = [
  ['Head', 'HeadTop_End', ['Head', 'HeadTop_End'], 0.75, 0.07, true],
  ['Neck', 'Head', ['Neck'], 0.75, 0.05],
  ['Spine2', 'Neck', ['Spine2', 'LeftShoulder', 'RightShoulder'], 0.5, 0.1, true],
  ['Spine', 'Spine2', ['Spine', 'Spine1'], 0.5, 0.1],
  ['Hips', 'Spine', ['Hips'], 0.5, 0.1],
];
for (const S of ['Left', 'Right']) SOLID.push(
  [S + 'UpLeg', S + 'Leg', [S + 'UpLeg'], 0.75, 0.075], [S + 'Leg', S + 'Foot', [S + 'Leg'], 0.75, 0.06],
  [S + 'Foot', S + 'ToeBase', [S + 'Foot', S + 'ToeBase'], 0.75, 0.05],
  [S + 'Arm', S + 'ForeArm', [S + 'Arm'], 0.75, 0.05], [S + 'ForeArm', S + 'Hand', [S + 'ForeArm'], 0.75, 0.04],
  [S + 'Hand', S + 'HandMiddle1', [S + 'Hand'], 0.75, 0.035],
);
const key = (fa, fb) => fa + '>' + fb;
// fingers count as the hand; unnamed helper bones count as the nearest named parent
function partOf(rig, bone){
  for (let p = bone; p && p.isBone; p = p.parent) {
    const c = rig.cn.get(p);
    if (c && c[0] !== '@') return c.replace(/^(Left|Right)Hand.+$/, '$1Hand');
  }
  return null;
}
// [from, to, radius] per solid part of this rig (body heights), measured on first use
export function solidDefs(rig){
  if (rig._solid) return rig._solid;
  const of = new Map(); SOLID.forEach(([, , bones], i) => bones.forEach(b => of.set(b, i)));
  const segs = SOLID.map(([fa, fb]) => capsules(rig, [[fa, fb, 0]])[0]);
  const dist = SOLID.map(() => []), v = new THREE.Vector3(), ab = new THREE.Vector3();
  rig.root.traverse(o => {
    if (!o.isSkinnedMesh || !o.visible) return;
    const g = o.geometry.attributes, step = Math.max(1, (g.position.count / 12000) | 0);
    for (let i = 0; i < g.position.count; i += step) {
      let best = 0, bi = 0;
      for (let k = 0; k < 4; k++) { const w = g.skinWeight.getComponent(i, k); if (w > best) { best = w; bi = g.skinIndex.getComponent(i, k); } }
      const j = of.get(partOf(rig, o.skeleton.bones[bi])), s = segs[j];
      if (j === undefined || !s) continue;
      v.fromBufferAttribute(g.position, i); o.applyBoneTransform(i, v); v.applyMatrix4(o.matrixWorld);
      // only skin beside the segment: the ends (a shoulder, a heel) would make it too fat
      ab.subVectors(s.b, s.a); const u = v.clone().sub(s.a).dot(ab) / Math.max(1e-9, ab.lengthSq());
      if (u > 0.15 && u < 0.85) dist[j].push(segmentDistance(s.a, s.b, v, v).dist / rig.H);
    }
  });
  return rig._solid = SOLID.map(([fa, fb, , q, r0, inset], i) => {
    const d = dist[i].sort((x, y) => x - y), r = d.length >= 20 ? d[Math.floor(q * (d.length - 1))] : r0;
    const len = segs[i] ? segs[i].a.distanceTo(segs[i].b) / rig.H : 0;   // bones are rigid: one length for every pose
    return [fa, fb, r, inset && len > 1e-6 ? -Math.min(0.95, r / len) : 0];
  });
}
export const solidCapsules = rig => capsules(rig, solidDefs(rig));
function solidRadius(rig, fa, fb){ const d = solidDefs(rig).find(s => s[0] === fa && s[1] === fb); return d ? d[2] : 0.05; }
// Limbs (and the head) as chains of solid segments, turned at their root joint (see squeeze).
const CHAINS = {
  legs: ['Left', 'Right'].map(S => ({ root: S + 'UpLeg', segs: [[S + 'UpLeg', S + 'Leg'], [S + 'Leg', S + 'Foot'], [S + 'Foot', S + 'ToeBase']] })),
  arms: ['Left', 'Right'].map(S => ({ root: S + 'Arm', segs: [[S + 'Arm', S + 'ForeArm'], [S + 'ForeArm', S + 'Hand'], [S + 'Hand', S + 'HandMiddle1']] })),
  head: [{ root: 'Neck', segs: [['Neck', 'Head'], ['Head', 'HeadTop_End']] }],
};
export const TRUNK_PARTS = new Set(['Head', 'Neck', 'Spine2', 'Spine', 'Hips']);
const _q1 = new THREE.Quaternion(), _q2 = new THREE.Quaternion(), _q3 = new THREE.Quaternion(), _ax = new THREE.Vector3();
// turn `bone` by `angle` about a world axis, keeping its parent
function rotateWorld(bone, axis, angle){
  _q1.setFromAxisAngle(axis, angle);
  bone.getWorldQuaternion(_q2); bone.parent.getWorldQuaternion(_q3);
  bone.quaternion.copy(_q3.invert().multiply(_q1.multiply(_q2)));
  bone.updateMatrixWorld(true);
}
// Limbs of `rig` close round a part of another body (legs round a neck): each chain of the
// groups in `chains` is turned at its root until its thigh or shin (upper arm or forearm) just
// touches `target` ({a, b, r}, a solid capsule), by `weight` of the way (to ease it in and out).
// Each side closes from where it is, so legs that straddle a neck squeeze it from both sides.
export function squeeze(rig, target, chains = ['legs'], weight = 1, iterations = 3){
  for (const ch of chains.flatMap(c => CHAINS[c])) {
    if (!rig.b[ch.root]) continue;
    const defs = ch.segs.slice(0, 2).map(([fa, fb]) => [fa, fb, solidRadius(rig, fa, fb)]);
    for (let it = 0; it < iterations; it++) {
      let best = null;
      for (const c of capsules(rig, defs)) {
        const s = segmentDistance(c.a, c.b, target.a, target.b), gap = s.dist - c.r - target.r;
        if (!best || gap < best.gap) best = { gap, limb: s.from, body: s.to };
      }
      if (!best || best.gap <= 0.002 * rig.H) break;
      const J = rig.b[ch.root].getWorldPosition(new THREE.Vector3());
      const lever = best.limb.clone().sub(J), L = lever.length(), toward = best.body.clone().sub(best.limb);
      if (L < 1e-6 || toward.lengthSq() < 1e-10) break;
      _ax.crossVectors(lever, toward.normalize());
      if (_ax.lengthSq() < 1e-10) break;
      rotateWorld(rig.b[ch.root], _ax.normalize(), weight * Math.min(0.5, best.gap / L));
    }
  }
}
export const solidPart = (rig, bone) => solidCapsules(rig).find(c => c.name === bone);
// the trunk plus the thighs near the hip: further out a thigh can turn at the hip instead
export const HIP_PARTS = new Set([...TRUNK_PARTS, 'LeftUpLeg', 'RightUpLeg']);
const nearHip = c => /UpLeg$/.test(c.name) ? { ...c, b: c.a.clone().lerp(c.b, 0.4) } : c;
// The deepest overlap between parts `pa` of posed rig `a` and parts `pb` of rig `b`, with the way
// to push `b` out of `a` (a unit vector), or null when apart. Turning limbs can't fix two torsos
// inside each other: one body has to move.
export function overlap(a, b, pa = TRUNK_PARTS, pb = TRUNK_PARTS){
  const sa = solidCapsules(a).filter(u => pa.has(u.name)).map(nearHip), sb = solidCapsules(b).filter(u => pb.has(u.name)).map(nearHip);
  let best = null;
  for (const u of sa) for (const w of sb) {
    const s = segmentDistance(u.a, u.b, w.a, w.b), depth = u.r + w.r - s.dist;
    if (depth > 0 && (!best || depth > best.depth)) best = { depth, dir: s.to.clone().sub(s.from) };
  }
  if (!best) return null;
  if (best.dir.lengthSq() < 1e-10) best.dir.set(0, 1, 0); else best.dir.normalize();
  return best;
}
// the same for two bodies on the ground: the way out along the ground only (null when apart, or
// when they are stacked straight on top of each other)
export function trunkOverlap(a, b){
  const o = overlap(a, b); if (!o) return null;
  o.dir.setY(0);
  if (o.dir.lengthSq() < 1e-6) return null;
  o.dir.normalize();
  return o;
}
// first touching pair, or null
export function touch(hits, hurts, slack = 0){
  let best = null;
  for (const h of hits) for (const u of hurts) {
    const { dist, point } = segmentDistance(h.a, h.b, u.a, u.b);
    const gap = dist - h.r - u.r;
    if (gap <= slack && (!best || gap < best.gap)) best = { gap, point, part: u.name };
  }
  return best;
}

// Debug drawing: one translucent capsule mesh per capsule, updated every frame.
export class CapsuleView {
  constructor(scene, color){ this.scene = scene; this.mat = new THREE.MeshBasicMaterial({ color, transparent: true, opacity: 0.28, depthWrite: false }); this.meshes = []; }
  show(list){
    while (this.meshes.length < list.length) { const m = new THREE.Mesh(new THREE.CapsuleGeometry(1, 1, 3, 10), this.mat); m.renderOrder = 5; this.scene.add(m); this.meshes.push(m); }
    this.meshes.forEach((m, i) => {
      const c = list[i]; m.visible = !!c; if (!c) return;
      const len = c.a.distanceTo(c.b);
      m.position.copy(c.a).lerp(c.b, 0.5);
      m.quaternion.setFromUnitVectors(new THREE.Vector3(0, 1, 0), len > 1e-6 ? c.b.clone().sub(c.a).normalize() : new THREE.Vector3(0, 1, 0));
      // CapsuleGeometry(1, 1) is 3 units tall: scale the radius on x/z and the total height on y
      m.scale.set(c.r, (len + 2 * c.r) / 3, c.r);
    });
  }
  hide(){ this.meshes.forEach(m => m.visible = false); }
}
