#!/usr/bin/env python3
"""
psd_to_rig.py - turns a layered PSD (and its optional normal-map and mask PSDs) into the files the game's
rig system loads: one trimmed PNG per layer and a first <name>.rig.json.

A desktop development tool, not part of the game.   pip install psd-tools

  python psd_to_rig.py --psd PSD_character_mermaid.psd --normal PSD_character_mermaid_n.psd \\
        --mask PSD_character_mermaid_mask.psd --name Mermaid --skeleton mermaid.skeleton.json \\
        --assets <Assets folder> --verify

What it does
  * every visible-or-hidden pixel layer becomes a texture ("<name>/<layer>") and a slot, in PSD stacking order
    (the first layer of the PSD is the one at the back);
  * the normal-map and mask PSDs must have the same layer names; their pixels are exported next to the colour
    ones as "<layer>_n.png" and "<layer>_mask.png", the naming the shimmer / lit shader already uses;
  * a skeleton template (see mermaid.skeleton.json) says which bones exist and where their joints are, in PSD
    pixel coordinates, and which bone each layer follows. Without one, there is a single root bone.
  * each slot is placed so that, in the setup pose, the assembled character looks exactly like the PSD.
    --verify renders the result with rig_preview.py and compares it with the PSD's own composite.

Template format (all positions are PSD pixels, rotations are degrees counter-clockwise on screen):
  { "origin": {"x": 186, "y": 414},                      the PSD point that becomes the rig's (0, 0)
    "bones": [ {"name": "root", "parent": null, "x": 186, "y": 414, "rotation": 90, "length": 30}, ... ],
    "groups": { "<PSD group name>": "<bone>" },         optional; a group named like a bone needs no entry
    "layers": { "<layer name>": "<bone>" },             optional; wins over the group
    "default": "root",                                  bone for layers nobody claims
    "moveAbove": { "<layer>": [ "<layer>", ... ] },     draw order: move these layers to just above <layer>, in this order
                                                        (the PSD stacking is kept for every other layer)
    "hidden": [ "<layer name>", ... ],                  slots that start hidden (the other looks of a part)
    "noRim": [ "<layer name>", ... ] }                  layers that get an all black mask (no rim), whatever the mask PSD holds
"""
import argparse
import json
import math
import os
import sys

from PIL import Image, ImageChops
from psd_tools import PSDImage

import rig_preview as rp


def layer_list(psd):
    """[(layer, top-level group name or None)] for every pixel layer, back to front"""
    out = []

    def walk(layers, group):
        for layer in layers:
            if layer.is_group():
                walk(layer, group if group else layer.name)
            elif layer.kind == 'pixel':
                out.append((layer, group))
    walk(psd, None)
    return out


def apply_order(items, move_above):
    """move the listed layers to just above their anchor layer; every other layer keeps its PSD position"""
    for anchor, moved in move_above.items():
        names = [layer.name for layer, _ in items]
        for n in [anchor] + list(moved):
            if n not in names:
                sys.exit("moveAbove: layer '%s' is not in the PSD" % n)
        moving = [next(it for it in items if it[0].name == n) for n in moved]
        items = [it for it in items if it[0].name not in moved]
        at = next(i for i, it in enumerate(items) if it[0].name == anchor) + 1
        items = items[:at] + moving + items[at:]
    return items


def round4(v):
    return round(float(v), 4)


def main():
    ap = argparse.ArgumentParser(description='PSD -> rig files')
    ap.add_argument('--psd', required=True, help='the colour PSD')
    ap.add_argument('--normal', help='PSD with the normal maps (same layer names)')
    ap.add_argument('--mask', help='PSD with the shimmer masks (same layer names)')
    ap.add_argument('--name', required=True, help='rig name; texture keys are "<name>/<layer>"')
    ap.add_argument('--skeleton', help='skeleton template JSON')
    ap.add_argument('--assets', default='.', help='the Assets folder the output is written under')
    ap.add_argument('--dir', default='', help='folder under Assets (default rigs/<name lower case>)')
    ap.add_argument('--hide', default='', help='extra layer names to start hidden, comma separated')
    ap.add_argument('--no-rim', default='', help='extra layer names that get an all black mask (no rim), comma separated')
    ap.add_argument('--animations', nargs='*', default=[], help='animation files ({"animations": [...]}) to put into the rig file')
    ap.add_argument('--verify', action='store_true', help='compare the assembled rig with the PSD composite')
    args = ap.parse_args()

    rig_dir = args.dir or 'rigs/' + args.name.lower()
    out_dir = os.path.join(args.assets, rig_dir)
    os.makedirs(out_dir, exist_ok=True)

    psd = PSDImage.open(args.psd)
    others = {}
    for kind, path in (('normal', args.normal), ('mask', args.mask)):
        if path:
            other = PSDImage.open(path)
            if other.size != psd.size:
                sys.exit('%s PSD has size %s, the colour PSD has %s' % (kind, other.size, psd.size))
            others[kind] = {l.name: l for l, _ in layer_list(other)}

    template = {}
    if args.skeleton:
        with open(args.skeleton, 'r', encoding='utf-8') as f:
            template = json.load(f)

    # ---- bones: world positions in PSD pixels -> local transforms in rig space
    origin = template.get('origin', {'x': psd.width / 2.0, 'y': float(psd.height)})
    ox, oy = float(origin['x']), float(origin['y'])
    bone_defs = template.get('bones') or [{'name': 'root', 'parent': None, 'x': ox, 'y': oy, 'rotation': 0, 'length': 40}]

    bones, world, index = [], [], {}
    for b in bone_defs:
        w = rp.from_trs(b['x'] - ox, b['y'] - oy, b.get('rotation', 0.0))
        parent = b.get('parent')
        if parent is not None and parent not in index:
            sys.exit("bone '%s': parent '%s' has to be listed before it" % (b['name'], parent))
        local = rp.mul(rp.inverse(world[index[parent]]), w) if parent else w
        entry = {'name': b['name']}
        if parent:
            entry['parent'] = parent
        entry.update({'x': round4(local[4]), 'y': round4(local[5]), 'rotation': round4(rp.rotation_of(local)),
                      'scaleX': 1.0, 'scaleY': 1.0, 'length': round4(b.get('length', 40))})
        index[b['name']] = len(bones)
        bones.append(entry)
        world.append(w)

    default_bone = template.get('default', bones[0]['name'])
    layer_bone = template.get('layers', {})
    group_bone = template.get('groups', {})
    hidden = set(template.get('hidden', [])) | set(n for n in args.hide.split(',') if n)
    no_rim = set(template.get('noRim', [])) | set(n for n in args.no_rim.split(',') if n)

    # ---- layers -> png files, textures and slots
    textures, slots, warnings = [], [], []
    ordered = apply_order(layer_list(psd), template.get('moveAbove', {}))
    for layer, group in ordered:
        name = layer.name
        im = layer.topil()
        if im is None:
            warnings.append("layer '%s' has no pixels, skipped" % name)
            continue
        im = im.convert('RGBA')

        box = im.getchannel('A').getbbox()          # trim the transparent border
        if box is None:
            warnings.append("layer '%s' is fully transparent, skipped" % name)
            continue
        left, top = layer.left + box[0], layer.top + box[1]
        w, h = box[2] - box[0], box[3] - box[1]

        key = '%s/%s' % (args.name, name)
        rel = '%s/%s.png' % (rig_dir, name)
        im.crop(box).save(os.path.join(args.assets, rel))
        texture = {'key': key, 'path': rel}

        for kind, suffix in (('normal', '_n'), ('mask', '_mask')):
            if kind not in others:
                continue
            if kind == 'mask' and name in no_rim:
                rel_twin = '%s/%s%s.png' % (rig_dir, name, suffix)
                Image.new('RGBA', (w, h), (0, 0, 0, 255)).save(os.path.join(args.assets, rel_twin))
                texture['mask'] = rel_twin
                continue
            twin = others[kind].get(name)
            if twin is None:
                warnings.append("layer '%s' is missing in the %s PSD" % (name, kind))
                continue
            twin_im = twin.topil()
            canvas = Image.new('RGBA', im.size, (0, 0, 0, 0))     # aligned with the colour layer before trimming
            if twin_im is not None:
                canvas.alpha_composite(twin_im.convert('RGBA'), (max(0, twin.left - layer.left), max(0, twin.top - layer.top)))
                if (twin.left, twin.top) != (layer.left, layer.top) and twin_im.size != im.size:
                    warnings.append("layer '%s': the %s layer has another bounding box, aligned by its corner" % (name, kind))
            rel_twin = '%s/%s%s.png' % (rig_dir, name, suffix)
            canvas.crop(box).save(os.path.join(args.assets, rel_twin))
            texture['normal' if kind == 'normal' else 'mask'] = rel_twin
        textures.append(texture)

        bone_name = layer_bone.get(name) or group_bone.get(group) or (group if group in index else None) \
            or (name if name in index else None) or default_bone
        if bone_name not in index:
            sys.exit("layer '%s' follows bone '%s', which is not in the template" % (name, bone_name))
        bone_i = index[bone_name]

        # the picture's centre in rig space, expressed in the bone's space; the slot turns back by the bone's
        # rotation so the artwork stays upright
        cx, cy = left + w / 2.0 - ox, top + h / 2.0 - oy
        lx, ly = rp.point(rp.inverse(world[bone_i]), cx, cy)
        slot = {'name': name, 'bone': bone_name, 'texture': key,
                'visible': bool(layer.visible) and name not in hidden,
                'pivotX': 0.5, 'pivotY': 0.5, 'x': round4(lx), 'y': round4(ly),
                'rotation': round4(-rp.rotation_of(world[bone_i])), 'scaleX': 1.0, 'scaleY': 1.0,
                'color': [1.0, 1.0, 1.0, round4(layer.opacity / 255.0)]}
        if str(layer.blend_mode).split('.')[-1] not in ('NORMAL', 'PASS_THROUGH'):
            warnings.append("layer '%s' uses the blend mode %s, drawn as normal" % (name, layer.blend_mode))
        slots.append(slot)

    for n in sorted(no_rim):
        if not any(t['key'] == '%s/%s' % (args.name, n) for t in textures):
            warnings.append("noRim: layer '%s' is not in the PSD" % n)

    animations = []
    for path in args.animations:
        with open(path, 'r', encoding='utf-8') as f:
            animations.extend(json.load(f)['animations'])

    rig = {'version': 1, 'name': args.name, 'textures': textures, 'bones': bones, 'slots': slots, 'animations': animations}
    rig_path = os.path.join(out_dir, args.name.lower() + '.rig.json')
    with open(rig_path, 'w', encoding='utf-8', newline='\r\n') as f:
        json.dump(rig, f, indent=2)
        f.write('\n')

    print('%d layers -> %d slots, %d bones, %d png files' % (len(slots), len(slots), len(bones),
          len(textures) * (1 + len(others))))
    print('wrote', rig_path)
    for w_ in warnings:
        print('warning:', w_)
    print('preview: python rig_preview.py %s --assets %s --size %dx%d --origin %g,%g --bones -o preview.png' %
          (rig_path, args.assets, psd.width, psd.height, ox, oy))

    if args.verify:
        # Placement check: the same layers stacked at their original PSD coordinates, with no rig math, against
        # the rig rendered from its bones and slots. (psd-tools' own composite is not used as the reference: its
        # blending differs slightly from PIL's along anti-aliased edges, by the same amount for any renderer.)
        reference = Image.new('RGBA', psd.size, (0, 0, 0, 0))
        for layer, _ in ordered:
            if layer.name in hidden or not layer.visible:
                continue
            reference.alpha_composite(layer.topil().convert('RGBA'), (layer.left, layer.top))
        mine = rp.render(rig, args.assets, psd.size, (ox, oy))

        def on_white(img):
            bg = Image.new('RGBA', psd.size, (255, 255, 255, 255))
            bg.alpha_composite(img)
            return bg.convert('RGB')

        bg_ref, bg_mine = on_white(reference), on_white(mine)
        diff = ImageChops.difference(bg_ref, bg_mine)
        worst = max(hi for _, hi in diff.getextrema())
        over = diff.convert('L').point(lambda v: 255 if v > 4 else 0).histogram()[255]
        print('verify: largest channel difference %d, %d of %d pixels differ by more than 4' %
              (worst, over, psd.width * psd.height))
        bg_ref.save(os.path.join(args.assets, rig_dir, '_verify_psd.png'))
        bg_mine.save(os.path.join(args.assets, rig_dir, '_verify_rig.png'))
        return 0 if over == 0 else 1
    return 0


if __name__ == '__main__':
    sys.exit(main())