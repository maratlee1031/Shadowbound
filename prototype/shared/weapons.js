// Weapons held in the hand (data: "weapons" in data/moves.json; C++: WeaponData).
// The mocap clips only move the hands as if they held something, so the weapon itself is a simple
// prop built here (blade, guard, handle and pommel; or a round shield) and placed on the hand from
// the hand's pose every frame. The blade's hitbox is taken from the same placement, so what you see
// is what hits. Sizes are in body heights.
import * as THREE from 'three';

const _p = (rig, n) => rig.b[n] ? rig.b[n].getWorldPosition(new THREE.Vector3()) : null;

// Where a fist holds a handle, from the bones of the hand: the handle runs across the knuckles
// (little finger -> index finger) and out past the thumb, through the middle of the curled
// fingers: the centre of all their joints (knuckle, middle joints, tip), which is inside the fist
// however big the hand or the glove is. { origin, axis (handle, toward the blade), palm (out of
// the palm), H }
const FINGERS = ['Index', 'Middle', 'Ring', 'Pinky'];
export function gripFrame(rig, hand){
  const S = /^Left/.test(hand) ? 'Left' : 'Right';
  const h = _p(rig, hand), i = _p(rig, S + 'HandIndex1'), p = _p(rig, S + 'HandPinky1') ?? _p(rig, S + 'HandRing1'), m = _p(rig, S + 'HandMiddle1');
  if (!h) return null;
  if (!i || !p || !m) {
    // no finger bones: point along the forearm, out of the hand
    const f = _p(rig, S + 'ForeArm'), axis = h.clone().sub(f).normalize();
    return { origin: h, axis, palm: new THREE.Vector3(0, 1, 0).cross(axis).normalize(), H: rig.H };
  }
  const axis = i.clone().sub(p).normalize();
  const fingers = m.clone().sub(h);
  fingers.addScaledVector(axis, -fingers.dot(axis)).normalize();          // square to the handle
  // the palm faces where the fingers curl to: for a right hand that is axis x fingers
  const palm = new THREE.Vector3().crossVectors(axis, fingers).multiplyScalar(S === 'Right' ? 1 : -1).normalize();
  const joints = FINGERS.flatMap(f => [1, 2, 3, 4].map(k => _p(rig, S + 'Hand' + f + k))).filter(Boolean);
  const origin = joints.length >= 8
    ? joints.reduce((a, b) => a.add(b), new THREE.Vector3()).divideScalar(joints.length)
    : i.clone().add(p).multiplyScalar(0.5).addScaledVector(fingers, 0.02 * rig.H).addScaledVector(palm, 0.022 * rig.H);
  return { origin, axis, palm, fingers, H: rig.H };
}

// How weapon `w` is held: the grip of its hand, and for a two-handed weapon the handle runs through
// both fists (the clips put the second hand right below the first), so the line between them
// steadies its direction. A weapon held in reverse ("reverse": true, a dagger held like an ice
// pick) points its blade out of the little-finger side of the fist.
export function holdFrame(rig, w){
  const hand = w.hand ?? 'RightHand', g = gripFrame(rig, hand); if (!g) return null;
  if (w.reverse) return { ...g, axis: g.axis.clone().negate() };
  if (!w.twoHanded) return g;
  const o = gripFrame(rig, /^Left/.test(hand) ? 'RightHand' : 'LeftHand'); if (!o) return g;
  const d = g.origin.clone().sub(o.origin), L = d.length() / rig.H;
  if (L > 0.25 || d.dot(g.axis) <= 0) return g;   // the other hand let go
  const axis = d.normalize().multiplyScalar(0.7).addScaledVector(g.axis, 0.3).normalize();
  const palm = g.palm.clone().addScaledVector(axis, -g.palm.dot(axis)).normalize();
  return { ...g, axis, palm };
}

// A blade bent into an arc toward its edge (`curve`: radians from root to tip, a claw knife):
// where its tip lies from the guard, along the handle (y) and toward the edge (x), body heights.
function tipOffset(w){
  const c = w.curve ?? 0, L = w.blade;
  if (Math.abs(c) < 1e-6) return { x: 0, y: L };
  const R = L / c;
  return { x: R * (1 - Math.cos(c)), y: R * Math.sin(c) };
}
// the blade of `w` in the posed `rig`: a capsule from the guard to the tip (world space); a curved
// blade's runs along its chord
export function bladeCapsule(rig, w){
  const g = holdFrame(rig, w); if (!g) return null;
  const a = g.origin.clone().addScaledVector(g.axis, (w.guardAt ?? 0.04) * g.H);
  const t = tipOffset(w), edge = new THREE.Vector3().crossVectors(g.axis, g.palm).normalize();
  const b = a.clone().addScaledVector(g.axis, t.y * g.H).addScaledVector(edge, t.x * g.H);
  return { a, b, r: (w.width ?? 0.03) * g.H, name: 'Blade' };
}
// a gun in the posed `rig`: its muzzle and the way it points (along the barrel, out over the
// index finger, square to the grip that runs through the fist)
export function muzzle(rig, w){
  const g = gripFrame(rig, w.hand ?? 'RightHand'); if (!g) return null;
  const dir = (g.fingers ?? new THREE.Vector3().crossVectors(g.palm, g.axis)).clone().normalize();
  const at = g.origin.clone().addScaledVector(g.axis, 0.035 * g.H).addScaledVector(dir, (w.barrel ?? 0.1) * g.H);
  return { at, dir };
}

// ----- the props -----
function bladeProp(w, mat){
  // built along +Y with the fist at the origin, in body heights (scaled to the rig on placing);
  // the edge faces +X, and a curved blade bends that way, in pieces
  const g = new THREE.Group(), at = w.guardAt ?? 0.04, width = w.width ?? 0.03, grip = w.grip ?? 0.09;
  const n = Math.abs(w.curve ?? 0) > 1e-6 ? 6 : 1, piece = w.blade / n, turn = (w.curve ?? 0) / n;
  let x = 0, y = at, a = 0;
  for (let i = 0; i < n; i++) {
    const seg = new THREE.Mesh(new THREE.BoxGeometry(width * 1.4, piece * 1.04, width * 0.25), mat);
    seg.rotation.z = -(a + turn / 2);   // tilt toward +X as the blade bends
    seg.position.set(x + Math.sin(a + turn / 2) * piece / 2, y + Math.cos(a + turn / 2) * piece / 2, 0);
    g.add(seg);
    x += Math.sin(a + turn / 2) * piece; y += Math.cos(a + turn / 2) * piece; a += turn;
  }
  const tip = new THREE.Mesh(new THREE.ConeGeometry(width * 0.7, width * 2.2, 4), mat);
  tip.rotation.set(0, Math.PI / 4, -a); tip.scale.z = 0.18;
  tip.position.set(x + Math.sin(a) * width * 1.1, y + Math.cos(a) * width * 1.1, 0);
  const guard = new THREE.Mesh(new THREE.BoxGeometry(w.guard ?? 0.1, width * 0.45, width * 0.6), mat);
  guard.position.y = at;
  const handle = new THREE.Mesh(new THREE.CylinderGeometry(width * 0.32, width * 0.32, grip + at, 8), mat);
  handle.position.y = (at - grip) / 2;
  g.add(tip, guard, handle);
  if (w.ring) {   // a karambit's finger ring at the end of the handle
    const ring = new THREE.Mesh(new THREE.TorusGeometry(0.016, 0.0045, 8, 18), mat);
    ring.position.y = -grip - 0.012;
    g.add(ring);
  } else {
    const pommel = new THREE.Mesh(new THREE.SphereGeometry(width * 0.5, 10, 8), mat);
    pommel.position.y = -grip;
    g.add(pommel);
  }
  return g;
}
function gunProp(w, mat){
  // the grip along +Y through the fist, the barrel along +Z over the index finger
  const g = new THREE.Group(), grip = w.grip ?? 0.06, b = w.barrel ?? 0.1, t = w.width ?? 0.025;
  const handle = new THREE.Mesh(new THREE.BoxGeometry(t * 0.9, grip, t * 1.4), mat);
  handle.position.set(0, -0.005, -0.004); handle.rotation.x = -0.25;
  const slide = new THREE.Mesh(new THREE.BoxGeometry(t * 1.0, t * 1.1, b + 0.03), mat);
  slide.position.set(0, 0.035, b / 2 - 0.01);
  const guard = new THREE.Mesh(new THREE.TorusGeometry(0.011, 0.0025, 6, 12, Math.PI), mat);
  guard.rotation.y = Math.PI / 2; guard.position.set(0, 0.022, 0.016);
  g.add(handle, slide, guard);
  return g;
}
function shieldProp(w, mat){
  const g = new THREE.Group(), r = w.radius ?? 0.16;
  const disc = new THREE.Mesh(new THREE.CylinderGeometry(r, r, 0.02, 28), mat);   // flat along its local Y
  const boss = new THREE.Mesh(new THREE.SphereGeometry(r * 0.22, 14, 10), mat);
  boss.scale.y = 0.5; boss.position.y = 0.012;
  g.add(disc, boss);
  return g;
}

const _m = new THREE.Matrix4(), _x = new THREE.Vector3(), _z = new THREE.Vector3(), _inv = new THREE.Matrix4();
// One fighter's weapons: built once, placed on the hands every frame, shown only while in use.
export class Gear {
  constructor(rig, defs, mat){
    this.rig = rig; this.items = new Map();
    for (const w of defs) {
      const obj = w.kind === 'shield' ? shieldProp(w, mat) : w.kind === 'gun' ? gunProp(w, mat) : bladeProp(w, mat);
      obj.matrixAutoUpdate = false; obj.visible = false;
      rig.root.add(obj);   // under the character, so it shares its material changes and leaves with it
      this.items.set(w.id, { w, obj });
    }
  }
  setMaterial(mat){ for (const { obj } of this.items.values()) obj.traverse(o => { if (o.isMesh) o.material = mat; }); }
  // show exactly the weapons in `ids`, placed on the hands of the current pose
  update(ids){
    const want = new Set(ids);
    this.rig.root.updateMatrixWorld(true);
    _inv.copy(this.rig.root.matrixWorld).invert();
    for (const [id, { w, obj }] of this.items) {
      obj.visible = want.has(id);
      if (!obj.visible) continue;
      const H = this.rig.H;
      if (w.kind === 'shield') {
        // strapped to the forearm: the face looks out of the back of the hand
        const S = /^Left/.test(w.hand) ? 'Left' : 'Right';
        const fa = _p(this.rig, S + 'ForeArm'), hd = _p(this.rig, S + 'Hand'), g = gripFrame(this.rig, w.hand);
        if (!fa || !hd || !g) { obj.visible = false; continue; }
        const along = hd.clone().sub(fa).normalize(), out = g.palm.clone().negate();
        out.addScaledVector(along, -out.dot(along)).normalize();
        const c = fa.clone().lerp(hd, 0.55).addScaledVector(out, 0.05 * H);
        _x.crossVectors(along, out);
        _m.makeBasis(_x, out, along).scale(_z.set(H, H, H)).setPosition(c);
      } else if (w.kind === 'gun') {
        // the grip through the fist, the barrel out over the index finger
        const g = gripFrame(this.rig, w.hand ?? 'RightHand'); if (!g) { obj.visible = false; continue; }
        _z.copy(g.fingers ?? new THREE.Vector3().crossVectors(g.palm, g.axis)).normalize();
        _x.crossVectors(g.axis, _z).normalize();
        _m.makeBasis(_x, g.axis, _z).scale(new THREE.Vector3(H, H, H)).setPosition(g.origin);
      } else {
        const g = holdFrame(this.rig, w); if (!g) { obj.visible = false; continue; }
        // blade flat toward the palm: the edge leads a cut
        _z.copy(g.palm); _x.crossVectors(g.axis, _z).normalize(); _z.crossVectors(_x, g.axis);
        _m.makeBasis(_x, g.axis, _z).scale(new THREE.Vector3(H, H, H)).setPosition(g.origin);
      }
      obj.matrix.multiplyMatrices(_inv, _m);
      obj.matrixWorldNeedsUpdate = true;
    }
  }
}
