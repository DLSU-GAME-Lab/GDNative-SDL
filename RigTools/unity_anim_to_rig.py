#!/usr/bin/env python3
"""
unity_anim_to_rig.py - converts a Unity AnimationClip (.anim, text YAML) into an animation of this project's rig format.

A desktop development tool, not part of the game.   pip install pyyaml

  python unity_anim_to_rig.py Animation_character_idle.anim --map mermaid.unity_map.json \\
        --rig <Assets>/rigs/mermaid/mermaid.rig.json --name idle -o idle.animations.json
  python psd_to_rig.py ... --animations idle.animations.json     (puts it into the rig file)

What carries over
  * Euler z curves  -> "rotate" tracks. A 2D rotation delta does not depend on the bone's axes, so it transfers exactly.
  * Position curves -> "translate" tracks, in pixels (--ppu pixels per Unity unit, default from the map, 100), y flipped
    (Unity is y up, the rig is y down). A position is expressed in the PARENT bone's axes, which this tool cannot see (the
    bones of a Unity sprite rig live in the prefab, not in the clip): a bone entry may carry "frameDegrees", the angle in
    degrees (counter-clockwise) between the Unity parent's axes and ours, to turn the offsets.
  * Scale curves    -> "scale" tracks (ratios); "swapAxes" swaps x and y when the Unity bone's axes are turned by 90 degrees.
  * IK targets (LimbSolver2D "targets") -> rotation of one of our bones: the hand of the Unity arm follows the target, so the
    bone is turned by the sideways part of the target's movement divided by its reach (small angle). Needs --rig.
  * Every value is a change from the clip's first key, because the Unity setup pose is not in the clip.
  * Curves: Unity keys carry tangents (cubic Hermite). A segment with flat tangents at both ends is exactly our "smooth" curve;
    every other segment is baked into short linear steps (--bake-rate keys per second). The tool reports the largest error.

What does not: skinned meshes (hair strands, tail segments are deformed by several bones in Unity; a cutout rig moves
rigid pictures), bones the map does not name. The report lists both, so the map can be extended.

Map file (JSON):
  { "ppu": 100,
    "bones": { "<unity bone name>": "<our bone>"  or  { "bone": "<our bone>", "gain": 1.0, "frameDegrees": 0,
                                                       "swapAxes": false, "channels": ["rotate","translate","scale"],
                                                       "alsoDrives": ["<another of our bones that gets the same track>"] } },
    "ik":    { "<unity target name>": { "bone": "<our bone>", "reach": 180, "gain": 1.0 } },
    "ignore": [ "<glob of unity bone names that are knowingly not converted>" ] }
Unity names are the last part of the curve's path ("root_bone/.../head_bone" -> "head_bone").
"""
import argparse
import fnmatch
import json
import math
import re
import sys

import yaml

import rig_preview as rp


# ----------------------------------------------------------------------------- reading the clip
def load_clip(path):
    text = open(path, encoding='utf-8').read()
    text = re.sub(r'^%.*\n', '', text, flags=re.M)               # %YAML / %TAG
    text = re.sub(r'^--- !u!\d+ &\d+', '---', text, flags=re.M)  # the object header
    loader = getattr(yaml, 'CSafeLoader', yaml.SafeLoader)
    return yaml.load(text, Loader=loader)['AnimationClip']


class Curve:
    def __init__(self, kind, path, keys):
        self.kind = kind
        self.path = path
        self.leaf = path.split('/')[-1]
        self.keys = keys     # [{'time', 'value': {x,y,z}, 'inSlope': {...}, 'outSlope': {...}}]

    def value(self, axis, t):
        """cubic Hermite, as Unity evaluates a key with tangents"""
        k = self.keys
        if t <= k[0]['time']:
            return k[0]['value'][axis]
        if t >= k[-1]['time']:
            return k[-1]['value'][axis]
        i = 1
        while k[i]['time'] <= t:
            i += 1
        a, b = k[i - 1], k[i]
        m0, m1 = a['outSlope'][axis], b['inSlope'][axis]
        if abs(m0) > 1e8 or abs(m1) > 1e8:                   # an infinite slope is a stepped key
            return a['value'][axis]
        dt = b['time'] - a['time']
        s = (t - a['time']) / dt
        s2, s3 = s * s, s * s * s
        return ((2 * s3 - 3 * s2 + 1) * a['value'][axis] + (s3 - 2 * s2 + s) * dt * m0 +
                (-2 * s3 + 3 * s2) * b['value'][axis] + (s3 - s2) * dt * m1)

    def flat(self, i, axes):
        """segment i -> i+1 has flat tangents at both ends on all given axes"""
        a, b = self.keys[i], self.keys[i + 1]
        return all(abs(a['outSlope'][ax]) < 1e-4 and abs(b['inSlope'][ax]) < 1e-4 for ax in axes)


def read_curves(clip):
    out = []
    for field, kind in (('m_EulerCurves', 'euler'), ('m_PositionCurves', 'position'), ('m_ScaleCurves', 'scale')):
        for c in clip.get(field) or []:
            out.append(Curve(kind, c['path'], c['curve']['m_Curve']))
    return out


# ----------------------------------------------------------------------------- converting one curve to one track
def rotate_delta(curve, gain):
    return lambda t: (gain * (curve.value('z', t) - curve.value('z', 0.0)), 0.0), ['z']


def translate_delta(curve, gain, ppu, frame):
    c, s = math.cos(math.radians(frame)), math.sin(math.radians(frame))

    def f(t):
        dx = curve.value('x', t) - curve.value('x', 0.0)
        dy = curve.value('y', t) - curve.value('y', 0.0)
        rx, ry = dx * c - dy * s, dx * s + dy * c            # into our parent's axes (Unity is y up) ...
        return (gain * ppu * rx, -gain * ppu * ry)           # ... then y down
    return f, ['x', 'y']


def scale_ratio(curve, swap):
    def f(t):
        x0, y0 = curve.value('x', 0.0) or 1.0, curve.value('y', 0.0) or 1.0
        x, y = curve.value('x', t) / x0, curve.value('y', t) / y0
        return (y, x) if swap else (x, y)
    return f, ['x', 'y']


def ik_rotation(curve, ppu, gain, u, reach):
    """a bone pointing along the screen direction u (y down) turns by the sideways part of the target's move / reach"""
    perp = (u[1], -u[0])                                      # u turned counter-clockwise on screen

    def f(t):
        vx = ppu * (curve.value('x', t) - curve.value('x', 0.0))
        vy = -ppu * (curve.value('y', t) - curve.value('y', 0.0))
        return (gain * math.degrees((vx * perp[0] + vy * perp[1]) / reach), 0.0)
    return f, ['x', 'y']


def build_track(curve, fn, axes, channel, bake_rate, duration):
    """keys for one channel: smooth segments where the Unity tangents are flat, baked linear steps elsewhere"""
    keys = []
    n = len(curve.keys)
    for i in range(n - 1):
        t0, t1 = curve.keys[i]['time'], curve.keys[i + 1]['time']
        if curve.flat(i, axes):
            keys.append((t0, fn(t0), 'smooth'))
        else:
            steps = max(2, math.ceil((t1 - t0) * bake_rate))
            for j in range(steps):
                t = t0 + (t1 - t0) * j / steps
                keys.append((t, fn(t), 'linear'))
    t_last = curve.keys[-1]['time']
    keys.append((t_last, fn(t_last), 'linear'))
    return keys


def to_json_keys(keys, channel):
    out = []
    for t, v, curve in keys:
        e = {'time': round(t, 4)}
        if channel == 'rotate':
            e['value'] = round(v[0], 4)
        else:
            e['x'] = round(v[0], 4)
            e['y'] = round(v[1], 4)
        e['curve'] = curve
        out.append(e)
    return out


def track_error(keys_json, channel, fn, duration, rate=240):
    worst = 0.0
    for i in range(int(duration * rate) + 1):
        t = i / rate
        got = rp.sample_keys(keys_json, t, channel)
        want = fn(t)
        worst = max(worst, abs(got[0] - want[0]), abs(got[1] - want[1]))
    return worst


def moving(keys, channel):
    """does the track change anything? (a curve that never leaves its first key is not worth a track)"""
    for _, v, _ in keys:
        if channel == 'scale':
            if abs(v[0] - 1.0) > 5e-4 or abs(v[1] - 1.0) > 5e-4:
                return True
        elif abs(v[0]) > 0.01 or abs(v[1]) > 0.01:
            return True
    return False


# ----------------------------------------------------------------------------- main
def main():
    ap = argparse.ArgumentParser(description='Unity .anim -> rig animation')
    ap.add_argument('clip')
    ap.add_argument('--map', required=True)
    ap.add_argument('--rig', help='the rig file (needed for IK targets: the setup direction of the bones)')
    ap.add_argument('--name', required=True, help='name of the animation in the rig')
    ap.add_argument('--ppu', type=float, help='pixels per Unity unit (default: the map, else 100)')
    ap.add_argument('--bake-rate', type=float, default=15.0, help='baked keys per second for segments with tangents')
    ap.add_argument('-o', '--out', required=True)
    args = ap.parse_args()

    clip = load_clip(args.clip)
    curves = read_curves(clip)
    spec = json.load(open(args.map, encoding='utf-8'))
    ppu = args.ppu or spec.get('ppu', 100.0)
    duration = float(clip['m_AnimationClipSettings']['m_StopTime'])

    rig = json.load(open(args.rig, encoding='utf-8')) if args.rig else None
    bone_index = {b['name']: i for i, b in enumerate(rig['bones'])} if rig else {}
    world = rp.build_pose(rig)[0] if rig else None

    tracks = {}          # (our bone, channel) -> (json keys, source description, error)
    used, report = set(), []

    def add(bone, channel, keys, source, fn):
        if (bone, channel) in tracks:
            sys.exit("two Unity bones drive the %s of '%s': %s and %s" % (channel, bone, tracks[(bone, channel)][1], source))
        if not moving(keys, channel):
            report.append("  %-34s %-9s no movement, no track" % (source, channel))
            return
        kj = to_json_keys(keys, channel)
        err = track_error(kj, channel, fn, duration)
        tracks[(bone, channel)] = (kj, source, err)
        report.append("  %-34s -> %-12s %-9s %3d keys, largest error %.4f %s" %
                      (source, bone, channel, len(kj), err, 'deg' if channel == 'rotate' else ('px' if channel == 'translate' else '')))

    for curve in curves:
        leaf = curve.leaf
        entry = spec.get('bones', {}).get(leaf)
        if entry is not None:
            e = {'bone': entry} if isinstance(entry, str) else entry
            abone = [e['bone']] + list(e.get('alsoDrives', []))
            for bone in abone:
                if rig and bone not in bone_index:
                    sys.exit("the map sends '%s' to '%s', which is not a bone of the rig" % (leaf, bone))
            channels = e.get('channels', ['rotate', 'translate', 'scale'])
            gain = e.get('gain', 1.0)
            used.add(curve.path)
            for bone in abone:
                if curve.kind == 'euler' and 'rotate' in channels:
                    fn, axes = rotate_delta(curve, gain)
                    add(bone, 'rotate', build_track(curve, fn, axes, 'rotate', args.bake_rate, duration), leaf + ' (euler)', fn)
                elif curve.kind == 'position' and 'translate' in channels:
                    fn, axes = translate_delta(curve, gain, ppu, e.get('frameDegrees', 0.0))
                    add(bone, 'translate', build_track(curve, fn, axes, 'translate', args.bake_rate, duration), leaf + ' (position)', fn)
                elif curve.kind == 'scale' and 'scale' in channels:
                    fn, axes = scale_ratio(curve, e.get('swapAxes', False))
                    add(bone, 'scale', build_track(curve, fn, axes, 'scale', args.bake_rate, duration), leaf + ' (scale)', fn)
            continue

        entry = spec.get('ik', {}).get(leaf)
        if entry is not None and curve.kind == 'position':
            if not rig:
                sys.exit("the map has IK targets: pass --rig so the setup direction of '%s' is known" % entry['bone'])
            bone = entry['bone']
            if bone not in bone_index:
                sys.exit("the map sends the IK target '%s' to '%s', which is not a bone of the rig" % (leaf, bone))
            angle = rp.rotation_of(world[bone_index[bone]])
            u = (math.cos(math.radians(angle)), -math.sin(math.radians(angle)))
            reach = entry.get('reach', rig['bones'][bone_index[bone]].get('length', 100.0))
            fn, axes = ik_rotation(curve, ppu, entry.get('gain', 1.0), u, reach)
            used.add(curve.path)
            add(bone, 'rotate', build_track(curve, fn, axes, 'rotate', args.bake_rate, duration), leaf + ' (IK target)', fn)

    # ---- the animation
    by_bone = {}
    for (bone, channel), (kj, source, err) in tracks.items():
        by_bone.setdefault(bone, {})[channel] = kj
    order = sorted(by_bone, key=lambda b: bone_index.get(b, 0))
    animation = {'name': args.name, 'duration': round(duration, 4), 'bones': []}
    for bone in order:
        entry = {'bone': bone}
        for channel in ('rotate', 'translate', 'scale'):
            if channel in by_bone[bone]:
                entry[channel] = by_bone[bone][channel]
        animation['bones'].append(entry)

    with open(args.out, 'w', encoding='utf-8', newline='\r\n') as f:
        json.dump({'animations': [animation]}, f, indent=2)
        f.write('\n')

    # ---- the report
    ignore = spec.get('ignore', [])
    skipped, unmapped = {}, {}
    for c in curves:
        if c.path in used:
            continue
        bucket = skipped if any(fnmatch.fnmatch(c.leaf, g) for g in ignore) else unmapped
        bucket.setdefault(c.leaf, set()).add(c.kind)
    print("clip '%s': %.2f s, %d curves, %s ppu" % (clip['m_Name'], duration, len(curves), ppu))
    print('converted:')
    print('\n'.join(report))
    print('knowingly not converted (map "ignore"): %s' % (', '.join(sorted(skipped)) or 'none'))
    print('NOT in the map (extend it if they matter): %s' % (', '.join('%s [%s]' % (k, '/'.join(sorted(v))) for k, v in sorted(unmapped.items())) or 'none'))
    total = sum(len(v[0]) for v in tracks.values())
    print("wrote %s: animation '%s', %d tracks, %d keys, largest error %.4f" %
          (args.out, args.name, len(tracks), total, max((v[2] for v in tracks.values()), default=0.0)))


if __name__ == '__main__':
    sys.exit(main())
