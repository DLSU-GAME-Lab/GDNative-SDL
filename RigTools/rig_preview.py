#!/usr/bin/env python3
"""
rig_preview.py - draws a .rig.json to a PNG with the same bone math as the C++ code (RigMatrix / RigPose).

A desktop development tool, not part of the game. Used to check what psd_to_rig.py produced and, later, to
produce reference images for the in-game renderer.

  python rig_preview.py rigs/mermaid/mermaid.rig.json --assets <Assets folder> -o preview.png
  python rig_preview.py ... --anim wave --time 0.5 --bones

Conventions (the same as RigMatrix.h): Y down, rotation in degrees and positive = counter-clockwise on screen,
matrix x' = a*x + c*y + tx, y' = b*x + d*y + ty.
"""
import argparse
import json
import math
import os
import sys

from PIL import Image, ImageDraw

DEG = math.pi / 180.0


# ----------------------------------------------------------------------------- matrices (a, b, c, d, tx, ty)
IDENTITY = (1.0, 0.0, 0.0, 1.0, 0.0, 0.0)


def from_trs(x, y, rot, sx=1.0, sy=1.0):
    r = rot * DEG
    c, s = math.cos(r), math.sin(r)
    return (c * sx, -s * sx, s * sy, c * sy, x, y)


def mul(p, l):
    """parent * local"""
    return (p[0] * l[0] + p[2] * l[1],
            p[1] * l[0] + p[3] * l[1],
            p[0] * l[2] + p[2] * l[3],
            p[1] * l[2] + p[3] * l[3],
            p[0] * l[4] + p[2] * l[5] + p[4],
            p[1] * l[4] + p[3] * l[5] + p[5])


def inverse(m):
    det = m[0] * m[3] - m[1] * m[2]
    if abs(det) < 1e-12:
        return IDENTITY
    a, b, c, d = m[3] / det, -m[1] / det, -m[2] / det, m[0] / det
    return (a, b, c, d, -(a * m[4] + c * m[5]), -(b * m[4] + d * m[5]))


def point(m, x, y):
    return (m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5])


def rotation_of(m):
    return math.atan2(-m[1], m[0]) / DEG


# ----------------------------------------------------------------------------- easing and sampling (RigData.cpp)
def ease(curve, t):
    t = min(1.0, max(0.0, t))
    if curve == 'quadIn':
        return t * t
    if curve == 'quadOut':
        return 1.0 - (1.0 - t) * (1.0 - t)
    if curve == 'quadInOut':
        return 2.0 * t * t if t < 0.5 else 1.0 - 2.0 * (1.0 - t) * (1.0 - t)
    if curve == 'cubicIn':
        return t * t * t
    if curve == 'cubicOut':
        return 1.0 - (1.0 - t) ** 3
    if curve == 'cubicInOut':
        return 4.0 * t * t * t if t < 0.5 else 1.0 - 4.0 * (1.0 - t) ** 3
    if curve == 'backOut':
        c1 = 1.70158
        c3 = c1 + 1.0
        u = t - 1.0
        return 1.0 + c3 * u * u * u + c1 * u * u
    if curve == 'bounceOut':
        n1, d1 = 7.5625, 2.75
        if t < 1.0 / d1:
            return n1 * t * t
        if t < 2.0 / d1:
            t -= 1.5 / d1
            return n1 * t * t + 0.75
        if t < 2.5 / d1:
            t -= 2.25 / d1
            return n1 * t * t + 0.9375
        t -= 2.625 / d1
        return n1 * t * t + 0.984375
    return t


def sample_keys(keys, time, channel):
    """value of a track at time: (x, y); before the first / after the last key the value is held"""
    def val(k):
        return (k['value'], 0.0) if channel == 'rotate' else (k['x'], k['y'])
    if time <= keys[0]['time']:
        return val(keys[0])
    if time >= keys[-1]['time']:
        return val(keys[-1])
    i = 1
    while keys[i]['time'] <= time:
        i += 1
    k0, k1 = keys[i - 1], keys[i]
    curve = k0.get('curve', 'linear')
    if curve == 'stepped':
        return val(k0)
    span = k1['time'] - k0['time']
    t = (time - k0['time']) / span if span > 0 else 1.0
    e = ease(curve, t)
    a, b = val(k0), val(k1)
    return (a[0] + (b[0] - a[0]) * e, a[1] + (b[1] - a[1]) * e)


# ----------------------------------------------------------------------------- pose
def build_pose(rig, anim_name=None, time=0.0):
    """local values of every bone (setup pose plus an optional animation), then the world matrices"""
    bones = rig['bones']
    index = {b['name']: i for i, b in enumerate(bones)}
    local = [dict(x=b.get('x', 0.0), y=b.get('y', 0.0), rot=b.get('rotation', 0.0),
                  sx=b.get('scaleX', 1.0), sy=b.get('scaleY', 1.0)) for b in bones]

    if anim_name:
        anim = next(a for a in rig.get('animations', []) if a['name'] == anim_name)
        for entry in anim.get('bones', []):
            i = index[entry['bone']]
            if entry.get('rotate'):
                local[i]['rot'] = bones[i].get('rotation', 0.0) + sample_keys(entry['rotate'], time, 'rotate')[0]
            if entry.get('translate'):
                v = sample_keys(entry['translate'], time, 'translate')
                local[i]['x'] = bones[i].get('x', 0.0) + v[0]
                local[i]['y'] = bones[i].get('y', 0.0) + v[1]
            if entry.get('scale'):
                v = sample_keys(entry['scale'], time, 'scale')
                local[i]['sx'] = bones[i].get('scaleX', 1.0) * v[0]
                local[i]['sy'] = bones[i].get('scaleY', 1.0) * v[1]

    world = []
    for i, b in enumerate(bones):
        l = local[i]
        m = from_trs(l['x'], l['y'], l['rot'], l['sx'], l['sy'])
        parent = b.get('parent')
        world.append(mul(world[index[parent]] if parent else IDENTITY, m))
    return world, index


# ----------------------------------------------------------------------------- drawing
def render(rig, assets, size, origin, anim=None, time=0.0, bones_overlay=False, root_matrix=IDENTITY):
    """the rig on a transparent canvas of `size`; `origin` is where rig (0, 0) lands on the canvas"""
    world, index = build_pose(rig, anim, time)
    canvas = Image.new('RGBA', size, (0, 0, 0, 0))
    textures = {}
    for t in rig.get('textures', []):
        path = os.path.join(assets, t['path'])
        textures[t['key']] = Image.open(path).convert('RGBA') if os.path.exists(path) else None

    to_canvas = (1.0, 0.0, 0.0, 1.0, origin[0], origin[1])

    for slot in rig.get('slots', []):
        color = slot.get('color', [1, 1, 1, 1])
        if not slot.get('visible', True) or color[3] <= 0.0:
            continue
        img = textures.get(slot.get('texture'))
        if img is None:
            continue

        w, h = img.size
        px, py = slot.get('pivotX', 0.5), slot.get('pivotY', 0.5)
        local = from_trs(slot.get('x', 0.0), slot.get('y', 0.0), slot.get('rotation', 0.0),
                         slot.get('scaleX', 1.0), slot.get('scaleY', 1.0))
        m = mul(to_canvas, mul(root_matrix, mul(world[index[slot['bone']]], local)))
        inv = inverse(m)

        # PIL maps an output pixel to a texture position: u = a*x + b*y + c, v = d*x + e*y + f
        coeff = (inv[0], inv[2], inv[4] + px * w,
                 inv[1], inv[3], inv[5] + py * h)
        layer = img.transform(size, Image.AFFINE, coeff, resample=Image.BILINEAR)

        if color[0] != 1 or color[1] != 1 or color[2] != 1 or color[3] != 1:
            r, g, b, a = layer.split()
            r = r.point(lambda v: int(v * color[0]))
            g = g.point(lambda v: int(v * color[1]))
            b = b.point(lambda v: int(v * color[2]))
            a = a.point(lambda v: int(v * color[3]))
            layer = Image.merge('RGBA', (r, g, b, a))
        canvas.alpha_composite(layer)

    if bones_overlay:
        draw = ImageDraw.Draw(canvas)
        for i, b in enumerate(rig['bones']):
            m = mul(to_canvas, mul(root_matrix, world[i]))
            length = b.get('length', 40.0)
            x0, y0 = point(m, 0, 0)
            x1, y1 = point(m, length, 0)
            draw.line([(x0, y0), (x1, y1)], fill=(255, 255, 0, 255), width=2)
            draw.ellipse([x0 - 4, y0 - 4, x0 + 4, y0 + 4], outline=(255, 0, 0, 255), width=2)
            draw.text((x0 + 5, y0 + 2), b['name'], fill=(0, 0, 0, 255))
    return canvas


def main():
    ap = argparse.ArgumentParser(description='draw a .rig.json to a PNG')
    ap.add_argument('rig')
    ap.add_argument('--assets', default='.', help='folder the texture paths of the rig are relative to')
    ap.add_argument('-o', '--out', default='preview.png')
    ap.add_argument('--size', default='', help='canvas WxH (default: the PSD size stored in the rig, or 512x512)')
    ap.add_argument('--origin', default='', help='where rig (0,0) lands on the canvas, X,Y')
    ap.add_argument('--anim', default=None)
    ap.add_argument('--time', type=float, default=0.0)
    ap.add_argument('--bones', action='store_true', help='draw the bones over the picture')
    ap.add_argument('--bg', default='', help='background colour, e.g. 40,40,48')
    args = ap.parse_args()

    with open(args.rig, 'r', encoding='utf-8') as f:
        rig = json.load(f)

    meta = rig.get('preview', {})
    size = tuple(int(v) for v in args.size.split('x')) if args.size else tuple(meta.get('size', (512, 512)))
    origin = tuple(float(v) for v in args.origin.split(',')) if args.origin else tuple(meta.get('origin', (size[0] / 2, size[1] / 2)))

    img = render(rig, args.assets, size, origin, args.anim, args.time, args.bones)
    if args.bg:
        bg = Image.new('RGBA', size, tuple(int(v) for v in args.bg.split(',')) + (255,))
        bg.alpha_composite(img)
        img = bg
    img.save(args.out)
    print('wrote', args.out, img.size)


if __name__ == '__main__':
    sys.exit(main())
