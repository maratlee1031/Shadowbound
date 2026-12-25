# How far apart the two bodies of a move for two stand. The packs animate each body from its own spot and say
# nowhere how far apart the two spots are, so it is worked out from the moves themselves: the distance at which the
# attacker's hands, feet and weapon touch the victim for longest without the bodies standing in one another. It comes
# within a few cm of the distances the game uses for its own (data/kombat.json), which are kept where there are any.
# Used by build_pairs.py (in the editor's python: it reads the clips).
import json, math, os, re
import unreal

STEP = 1 / 15                       # s between two looks at a clip
DISTANCES = range(60, 331, 10)      # cm tried
TOUCH = 24.0                        # cm from the victim's spine a hand touches it at ...
FOOT, BLADE = 22.0, 16.0            # ... a foot and a blade
INSIDE = 26.0                       # cm between two spines that stand in one another
SURE, PACK_SURE = 0.1, 0.08         # a score a pair's own best distance is taken from, and its pack's
APART = 75.0                        # cm the bodies keep at least where nothing tells (a blade's blow)

SPINE = ['root', 'pelvis', 'spine_01', 'spine_02', 'spine_03']
CHAINS = {'pelvis': SPINE[:2], 'chest': SPINE, 'head': SPINE + ['neck_01', 'head']}
for s in 'rl':
    CHAINS['hand_' + s] = SPINE + ['clavicle_' + s, 'upperarm_' + s, 'lowerarm_' + s, 'hand_' + s]
    CHAINS['foot_' + s] = SPINE[:2] + ['thigh_' + s, 'calf_' + s, 'foot_' + s]
KOMBAT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'data', 'kombat.json'))


class Held:
    """A weapon as one of the game's characters holds it: its mesh, its place in each hand, where its tip is."""

    def __init__(self, props):
        self.mesh = unreal.load_asset(props[0]['mesh'].split('.')[0])
        self.hands = [self._place(p) for p in props]
        b = self.mesh.get_bounds()
        middle, half = [b.origin.x, b.origin.y, b.origin.z], [b.box_extent.x, b.box_extent.y, b.box_extent.z]
        axis = half.index(max(half))
        ends = []
        for sign in (-1, 1):
            end = list(middle)
            end[axis] += sign * half[axis]
            ends.append(self.hands[0].transform_location(unreal.Vector(*end)))
        self.tip = max(ends, key=lambda v: v.length())

    @staticmethod
    def _place(p):
        k = p.get('scale', 1.0)
        r = p.get('rot', [0, 0, 0])
        return unreal.Transform(unreal.Vector(*p['loc']), unreal.Rotator(pitch=r[0], yaw=r[1], roll=r[2]), unreal.Vector(k, k, k))


class Track:
    """Where a clip's body is over time (cm, in its own space: it faces +Y)."""

    def __init__(self, clip, held=None):
        lib = unreal.AnimationLibrary
        self.at = {k: [] for k in CHAINS}
        self.tip = []
        t = 0.0
        while t <= clip.get_play_length():
            bones = {}
            for part, chain in CHAINS.items():
                x = unreal.Transform()
                for b in chain:
                    if b not in bones:
                        bones[b] = lib.get_bone_pose_for_time(clip, b, t, False)
                    x = unreal.MathLibrary.compose_transforms(bones[b], x)
                self.at[part].append(x.translation.to_tuple())
                if part == 'hand_r' and held:
                    self.tip.append(x.transform_location(held.tip).to_tuple())
            t += STEP
        self.n = len(self.at['pelvis'])


def from_segment(p, a, b):
    ab, ap = [b[i] - a[i] for i in range(3)], [p[i] - a[i] for i in range(3)]
    t = max(0.0, min(1.0, sum(x * y for x, y in zip(ab, ap)) / (sum(x * x for x in ab) or 1e-6)))
    return math.dist(p, [a[i] + ab[i] * t for i in range(3)])


def authored(attacker, victim):
    """(cm, the victim has its back turned) as the pack itself has the pair stand, from the Sample clips some packs
    bring (both bodies about one spot); None without them"""
    def sample(path):
        p = re.sub(r'/(Root|Inplace)/', '/Sample/', path)
        p = re.sub(r'_(Root|Inplace)$', '_Sample', p)
        return unreal.load_asset(p) if p != path and unreal.EditorAssetLibrary.does_asset_exist(p) else None

    def at(clip, bone):
        x = unreal.Transform()
        for b in CHAINS['hand_' + bone[-1]][:CHAINS['hand_' + bone[-1]].index(bone) + 1] if '_' in bone else SPINE[:2]:
            x = unreal.MathLibrary.compose_transforms(unreal.AnimationLibrary.get_bone_pose_for_time(clip, b, 0.0, False), x)
        return x.translation.to_tuple()

    clips = [sample(attacker), sample(victim)]
    if not all(clips):
        return None
    hips = [at(c, 'pelvis') for c in clips]
    across = [[r - l for r, l in zip(at(c, 'upperarm_r')[:2], at(c, 'upperarm_l')[:2])] for c in clips]
    return math.dist(hips[0][:2], hips[1][:2]), sum(a * b for a, b in zip(*across)) > 0


class Pair:
    """A move for two: an attacker's clip and the victim's made for it."""

    def __init__(self, pack, attacker, victim, held=None, name=None, source=None):
        self.pack, self.attacker, self.victim, self.held = pack, attacker, victim, held   # (clips: object paths)
        self.name = name or attacker.rsplit('/', 1)[1]   # (name: the pack's, for a clip copied under another)
        self.authored = authored(*(source or (attacker, victim)))   # (source: the pack's own two, for copied ones)
        self.behind = self.authored[1] if self.authored else bool(re.search(r'behind|_B_A$|ambush|stealth_kidney|sneak', self.name, re.I))
        self.clips = [unreal.load_asset(attacker), unreal.load_asset(victim)]
        if 'Mixamo' in pack:                  # (another skeleton's bones: nothing to measure)
            self.held, self.scores = None, {d: 0.0 for d in DISTANCES}
            return
        self.tracks = [Track(self.clips[0], held), Track(self.clips[1])]
        self.scores = {d: self._score(d) for d in DISTANCES}

    def _placed(self, part, i, d):
        p = self.tracks[1].at[part][i]
        return (p[0], p[1] + d, p[2]) if self.behind else (-p[0], d - p[1], p[2])

    def _score(self, d):
        a, n = self.tracks[0], min(t.n for t in self.tracks)
        score = 0.0
        for i in range(n):
            hips, chest, head = (self._placed(k, i, d) for k in ('pelvis', 'chest', 'head'))
            near = lambda p: min(from_segment(p, hips, chest), from_segment(p, chest, head))
            if min(near(a.at[k][i]) for k in ('pelvis', 'chest', 'head')) < INSIDE:
                score -= 2.0
            points = [(a.at['hand_r'][i], TOUCH), (a.at['hand_l'][i], TOUCH), (a.at['foot_r'][i], FOOT), (a.at['foot_l'][i], FOOT)]
            if a.tip:
                hand, tip = a.at['hand_r'][i], a.tip[i]
                points += [([hand[j] + (tip[j] - hand[j]) * f for j in range(3)], BLADE) for f in (0.55, 0.7, 0.85, 1.0)]
            score += any(near(p) < far for p, far in points)
        return score / n

    def closest(self, d):
        a, n = self.tracks[0], min(t.n for t in self.tracks)
        return min(math.dist(a.at['pelvis'][i][:2], self._placed('pelvis', i, d)[:2]) for i in range(n))

    def swaps(self, d):
        """whether the clips leave the victim on the attacker's other side, standing d apart at the start"""
        n = min(t.n for t in self.tracks)
        return self._placed('pelvis', n - 1, d)[1] < self.tracks[0].at['pelvis'][n - 1][1]

    def apart(self):   # the nearest they can stand without getting closer than APART at any time
        if not hasattr(self, 'tracks'):
            return 100
        return next((d for d in range(100, 271, 10) if min(self.closest(d), self.closest(d + 10)) >= APART), 160)


def game_distances():
    """attacker clip -> cm, for the moves for two in data/kombat.json (a copied clip's name: its pack's before its own)"""
    out = {}

    def walk(o):
        if isinstance(o, dict):
            if 'distance' in o and isinstance(o.get('attacker'), dict):
                out[o['attacker']['clip']] = o['distance']
            for v in o.values():
                walk(v)
        elif isinstance(o, list):
            for v in o:
                walk(v)
    walk(json.load(open(KOMBAT, encoding='utf-8')))
    return out


def space(pairs):
    """the distance of each of `pairs`, in their order"""
    game = game_distances()
    packs = {}
    for p in pairs:
        packs.setdefault((p.pack, p.name[:3] == 'SC_'), []).append(p)
    out = {}
    for ps in packs.values():
        whole = {d: sum(p.scores[d] for p in ps) / len(ps) for d in DISTANCES}
        usual = max(whole, key=whole.get)
        for p in ps:
            best = max(p.scores, key=p.scores.get)
            known = next((v for k, v in game.items() if k in (p.name, 'C_' + p.name, p.pack + '_' + p.name)), None)
            own = round(p.authored[0] / 5) * 5 if p.authored and 40 < p.authored[0] < 400 else None   # the pack's own says it
            out[id(p)] = (known if known else own if own else best if p.scores[best] >= SURE
                          else usual if whole[usual] >= PACK_SURE and len(ps) > 2 else p.apart())
    return [out[id(p)] for p in pairs]
