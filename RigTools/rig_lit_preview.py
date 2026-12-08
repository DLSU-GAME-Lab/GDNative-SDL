#!/usr/bin/env python3
"""
rig_lit_preview.py - draws a rig lit by shaders/rig_lit.frag, running that very shader on software OpenGL, so the lights
can be tuned without the game or a GPU.   pip install moderngl numpy pillow   (and Mesa's software GL on Linux)

  python rig_lit_preview.py <Assets>/rigs/mermaid/mermaid.rig.json --assets <Assets> --lights mermaid.lighting.json -o lit.png
  python rig_lit_preview.py ... --anim idle --time 2.0 --pos 175,330 --rot 20 --scale 1.2 --bg 60,60,70

Lights file (the game reads the same file with RigLighting::parse):
  { "ambient": [0.6, 0.8, 0.7], "rimPower": 1.5,
    "lights": [ { "direction": [-1, 0.2, 0.25], "color": [0, 1, 0.25], "body": 0.3, "rim": 2.0 }, ... up to 4 ] }
direction = towards the light, in screen space: x right, y DOWN, z towards the viewer. The lights are fixed in the world.
"""
import argparse
import json
import math
import os
import sys

import numpy as np
from PIL import Image

import rig_preview as rp

MAX_LIGHTS = 4


def load_lighting(path):
    spec = json.load(open(path, encoding='utf-8')) if path else {}
    return {
        'ambient': spec.get('ambient', [0.6, 0.6, 0.6]),
        'rimPower': spec.get('rimPower', 1.0),
        'lights': spec.get('lights', [])[:MAX_LIGHTS],
    }


def pack_uniforms(lighting, q, camera_angle_deg=0.0):
    """the 60 floats of the shader's Params block (std140): what RigLighting packs on the C++ side"""
    u = np.zeros(60, dtype=np.float32)
    u[0:4] = q
    u[4:7] = lighting['ambient']
    c, s = math.cos(math.radians(camera_angle_deg)), math.sin(math.radians(camera_angle_deg))
    for i, light in enumerate(lighting['lights']):
        x, y, z = light['direction']
        length = math.sqrt(x * x + y * y + z * z) or 1.0
        x, y, z = x / length, y / length, z / length
        x, y = x * c + y * s, -x * s + y * c            # the lights stand in the world: the camera turns them with the scene
        u[8 + 4 * i: 8 + 4 * i + 4] = (x, y, z, 1.0)
        u[24 + 4 * i: 24 + 4 * i + 3] = light['color']
        u[40 + 4 * i: 40 + 4 * i + 2] = (light.get('body', 0.0), light.get('rim', 0.0))
    u[56] = lighting['rimPower']
    return u


def orientation(m):
    """a part's world matrix -> q: the unit vectors its x and y axes point along (rotation and mirror, no scale)"""
    lx, ly = math.hypot(m[0], m[1]) or 1.0, math.hypot(m[2], m[3]) or 1.0
    return (m[0] / lx, m[1] / lx, m[2] / ly, m[3] / ly)


VERTEX = """
#version 330
in vec2 p; in vec2 uv; in vec4 col;
out vec2 v_uv; out vec4 v_color;
uniform vec2 size;
void main() { v_uv = uv; v_color = col; gl_Position = vec4(p.x / size.x * 2.0 - 1.0, 1.0 - p.y / size.y * 2.0, 0.0, 1.0); }
"""


def render(rig, assets, size, origin, lighting, anim=None, time=0.0, root_matrix=rp.IDENTITY, camera_angle=0.0, ctx=None):
    import moderngl
    ctx = ctx or moderngl.create_standalone_context(backend='egl')
    fs = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'shaders', 'rig_lit.frag'), encoding='utf-8').read()
    fs = fs.replace('#version 450', '#version 450 core\n#define RIG_GL_TEST', 1)
    prog = ctx.program(vertex_shader=VERTEX, fragment_shader=fs)
    prog['size'].value = (float(size[0]), float(size[1]))
    ubo = ctx.buffer(reserve=240)

    world, index = rp.build_pose(rig, anim, time)
    to_canvas = (1.0, 0.0, 0.0, 1.0, origin[0], origin[1])
    fbo = ctx.simple_framebuffer(size)
    fbo.use(); fbo.clear(0, 0, 0, 0)
    ctx.enable(moderngl.BLEND)
    ctx.blend_func = moderngl.SRC_ALPHA, moderngl.ONE_MINUS_SRC_ALPHA

    def tex(path, default):
        full = os.path.join(assets, path) if path else None
        img = Image.open(full).convert('RGBA') if full and os.path.exists(full) else Image.new('RGBA', (1, 1), default)
        t = ctx.texture(img.size, 4, img.tobytes())
        t.filter = (moderngl.LINEAR, moderngl.LINEAR)
        t.repeat_x = t.repeat_y = False
        return t, img.size

    textures = {t['key']: t for t in rig.get('textures', [])}
    for slot in rig.get('slots', []):
        color = slot.get('color', [1, 1, 1, 1])
        ref = textures.get(slot.get('texture'))
        if not slot.get('visible', True) or color[3] <= 0.0 or ref is None:
            continue
        d, (w, h) = tex(ref['path'], (255, 255, 255, 255))
        n, _ = tex(ref.get('normal'), (128, 128, 255, 255))       # a part without a normal map is lit as a flat surface
        k, _ = tex(ref.get('mask'), (0, 0, 0, 255))               # and has no rim
        px, py = slot.get('pivotX', 0.5), slot.get('pivotY', 0.5)
        local = rp.from_trs(slot.get('x', 0.0), slot.get('y', 0.0), slot.get('rotation', 0.0), slot.get('scaleX', 1.0), slot.get('scaleY', 1.0))
        m = rp.mul(to_canvas, rp.mul(root_matrix, rp.mul(world[index[slot['bone']]], local)))
        corners = [(-px * w, -py * h, 0, 0), ((1 - px) * w, -py * h, 1, 0), ((1 - px) * w, (1 - py) * h, 1, 1), (-px * w, (1 - py) * h, 0, 1)]
        verts = []
        for cx, cy, u_, v_ in corners:
            x, y = rp.point(m, cx, cy)
            verts += [x, y, u_, v_, color[0], color[1], color[2], color[3]]
        vbo = ctx.buffer(np.array(verts, dtype='f4').tobytes())
        ibo = ctx.buffer(np.array([0, 1, 2, 0, 2, 3], dtype='i4').tobytes())
        vao = ctx.vertex_array(prog, [(vbo, '2f 2f 4f', 'p', 'uv', 'col')], ibo)
        ubo.write(pack_uniforms(lighting, orientation(m), camera_angle).tobytes())
        ubo.bind_to_uniform_block(0)
        d.use(0); n.use(1); k.use(2)
        vao.render()
    img = Image.frombytes('RGBA', size, fbo.read(components=4)).transpose(Image.FLIP_TOP_BOTTOM)
    return img


def main():
    ap = argparse.ArgumentParser(description='draw a rig lit by rig_lit.frag')
    ap.add_argument('rig')
    ap.add_argument('--assets', default='.')
    ap.add_argument('--lights', default='')
    ap.add_argument('-o', '--out', default='lit.png')
    ap.add_argument('--size', default='350x574')
    ap.add_argument('--origin', default='186,414', help='where rig (0,0) lands on the canvas')
    ap.add_argument('--anim', default=None)
    ap.add_argument('--time', type=float, default=0.0)
    ap.add_argument('--pos', default='0,0', help='owner position added to the origin')
    ap.add_argument('--rot', type=float, default=0.0, help='owner rotation, degrees counter-clockwise')
    ap.add_argument('--scale', type=float, default=1.0)
    ap.add_argument('--bg', default='')
    args = ap.parse_args()

    rig = json.load(open(args.rig, encoding='utf-8'))
    size = tuple(int(v) for v in args.size.split('x'))
    origin = tuple(float(v) for v in args.origin.split(','))
    px, py = (float(v) for v in args.pos.split(','))
    root = rp.from_trs(px, py, args.rot, args.scale, args.scale)
    img = render(rig, args.assets, size, origin, load_lighting(args.lights), args.anim, args.time, root)
    if args.bg:
        bg = Image.new('RGBA', size, tuple(int(v) for v in args.bg.split(',')) + (255,))
        bg.alpha_composite(img); img = bg
    img.save(args.out)
    print('wrote', args.out)


if __name__ == '__main__':
    sys.exit(main())
