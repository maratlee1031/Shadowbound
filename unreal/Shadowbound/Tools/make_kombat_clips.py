"""Writes data/kombat_clips.json from the clip measurements (Saved/clip_measure.json, made by
measure_clips.py inside Unreal), for the clips data/kombat.json uses: each clip's length, how far
its body travels forward (root bone, cm) and how far each hand and foot is ahead of the body,
every 1/60 s, where the swing of each blow sets off, and when it touches a body standing at each distance. Run with plain Python from anywhere:  python make_kombat_clips.py
"""
import json
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
REPO = os.path.normpath(os.path.join(PROJECT, '..', '..'))
MEASURE = os.path.join(PROJECT, 'Saved', 'clip_measure.json')
KOMBAT = os.path.join(REPO, 'data', 'kombat.json')
OUT = os.path.join(REPO, 'data', 'kombat_clips.json')
LIMBS = ('hand_r', 'hand_l', 'foot_r', 'foot_l')
BLADES = ('blade_r', 'blade_l')   # blade tips, measured for the dual-blade pack
DIP = 4
BODY = 24.0                  # a body standing up is touched this near its middle (cm; kombat.json's "hurt")
LIMB = {'hand': 5.0, 'foot': 7.0, 'blade': 2.0}   # the fist, the foot, the edge: so much thicker than the bone
BAND = {'high': (95.0, 160.0), 'mid': (40.0, 150.0), 'low': (0.0, 90.0)}   # the part of a body (cm off the floor; the head's top at about 155) each height of blow goes for
NEAR, FAR, STEP = 20, 320, 5  # the distances (cm, middle to middle) a touch is looked for at
LEAD = 0.15                  # a touch is looked for this long before the blow at most (s): earlier, it is the wind-up


def clips_used(node, found):
    if isinstance(node, dict):
        for k, v in node.items():
            if k == 'clip' and isinstance(v, str):
                found.add(v)
            else:
                clips_used(v, found)
    elif isinstance(node, list):
        for v in node:
            clips_used(v, found)
    return found


def blows_of(kombat):
    """{clip: {limb: {times it strikes}}} over every attack"""
    out = {}
    for fighter in kombat['characters'].values():
        for attack in fighter.get('attacks', {}).values():
            for blow in [attack['hit']] + [dict(attack['hit'], **m) for m in attack.get('more', [])]:
                out.setdefault(attack['clip'], {}).setdefault(blow['limb'], set()).add(blow['time'])
    return out


def heights_of(kombat):
    """{(clip, limb, time): the height the blow goes for (high / mid / low)}"""
    out = {}
    for fighter in kombat['characters'].values():
        for attack in fighter.get('attacks', {}).values():
            for blow in [attack['hit']] + [dict(attack['hit'], **m) for m in attack.get('more', [])]:
                out[(attack['clip'], blow['limb'], blow['time'])] = blow.get('height', 'mid')
    return out


def touch_of(tracks, limb, blow, height):
    """when the limb first touches a body standing d cm ahead (its middle), for d from NEAR to FAR every STEP:
    the clip time, from LEAD before the blow up to a frame after it, or -1: it never does there.
    A blade touches with any part of it, from the hand to the tip"""
    root = tracks['root']
    tip = tracks.get(limb)
    hand = tracks[limb.replace('blade', 'hand')] if limb.startswith('blade') else None
    if tip is None:
        tip, hand = tracks[limb.replace('blade', 'hand')], None
    lo, hi = BAND.get(height, BAND['mid'])
    reach = BODY + LIMB[limb.split('_')[0]]
    first = max(0, round((blow - LEAD) * 60))
    last = min(len(root) - 1, round(blow * 60) + 1)
    points = []   # every frame of the swing: the touching points (across, ahead) at a height inside the band
    for i in range(first, last + 1):
        ends = [tip[i]] if hand is None else [[hand[i][k] + (tip[i][k] - hand[i][k]) * u for k in range(3)] for u in (0.2, 0.4, 0.6, 0.8, 1.0)]
        points.append((i, [(p[0] - root[i][0], p[1] - root[i][1]) for p in ends if lo <= p[2] <= hi]))
    out = []
    for d in range(NEAR, FAR + 1, STEP):
        at = next((i for i, ps in points if any(math.hypot(x, y - d) <= reach for x, y in ps)), None)
        out.append(round(at / 60, 3) if at is not None else -1)
    return out


def swing_of(tracks, limb, blow):
    """where the limb sets off for the blow (before that it moves at less than 3/10 of the swing's top speed; a
    lull of up to DIP frames inside the swing does not end it), and the share of its way it has gone every 1/60 s
    from there"""
    track = tracks.get(limb) or tracks[limb.replace('blade', 'hand')]
    at = [[p[k] - r[k] for k in range(3)] for p, r in zip(track, tracks['root'])]
    speed = [math.dist(a, b) for a, b in zip(at, at[1:])]
    hit = min(len(speed) - 1, round(blow * 60))
    top = max(range(max(0, hit - 9), min(len(speed), hit + 3)), key=lambda i: speed[i])
    i = min(top, hit)
    while i > 0:
        back = next((k for k in range(1, DIP + 2) if i - k >= 0 and speed[i - k] > 0.3 * speed[top]), None)
        if back is None:
            break
        i -= back
    gone = [0.0]
    for k in range(i, hit):
        gone.append(gone[-1] + speed[k])
    return min(i / 60, blow), [round(g / gone[-1], 3) for g in gone] if gone[-1] > 0 else []


def main():
    measured = json.load(open(MEASURE, encoding='utf-8'))
    kombat = json.load(open(KOMBAT, encoding='utf-8'))
    used = sorted(clips_used(kombat, set()))
    blows = blows_of(kombat)
    heights = heights_of(kombat)
    out = {}
    for name in used:
        if name not in measured:
            print('not measured:', name)
            continue
        s = measured[name]['at60']
        root = s['root']
        y0 = root[0][1]   # the mannequin faces +Y
        out[name] = {
            'length': measured[name]['length'],
            # how far ahead of the root bone the hips start: the presenter shifts the pose back by it
            # (a few clips, like a get-up, start with the root left behind the body)
            'anchor': round(s['pelvis'][0][1] - root[0][1], 1),
            'travel': [round(r[1] - y0, 1) for r in root],
            # (and the head: how far a body bent over or leaning back has it from where it stood)
            'ahead': {limb: [round(p[1] - r[1], 1) for p, r in zip(s[limb], root)] for limb in LIMBS + BLADES + ('head',) if limb in s},
            # how high each hand and foot (and the hips) are off the floor: an airborne body is hit only
            # by a limb at its height
            'height': {limb: [round(p[2], 1) for p in s[limb]] for limb in LIMBS + BLADES + ('pelvis', 'head') if limb in s},
        }
        if name in blows:   # [time of the blow, where its swing sets off, the share of its way gone every 1/60 s]
            out[name]['swings'] = {limb: [[t, round(f, 3), p] for t in sorted(times) for f, p in [swing_of(s, limb, t)]]
                                   for limb, times in blows[name].items()}
            # [time of the blow, the clip time it touches a body standing NEAR, NEAR + STEP, ... FAR cm away (-1: never)]
            out[name]['touches'] = {limb: [[t, touch_of(s, limb, t, heights.get((name, limb, t), 'mid'))]
                                           for t in sorted(times)] for limb, times in blows[name].items()}
    doc = {'note': 'generated by unreal/Shadowbound/Tools/make_kombat_clips.py from the clips themselves; do not edit',
           'touch': {'near': NEAR, 'step': STEP, 'body': BODY},
           'clips': out}
    with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(doc, f, separators=(',', ':'))
        f.write('\n')
    print(f'{len(out)} clips -> {OUT}')


if __name__ == '__main__':
    main()
