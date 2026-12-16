// rig_lit.frag - static lighting for the parts of a rig, for SDL's GPU renderer (SDL_GPURenderState).
//
// Compile:  glslangValidator -V rig_lit.frag -o rig_lit.frag.spv        (the .spv goes to Assets/shaders/)
//
// Interface (what SDL expects of a custom fragment shader, and what ShaderManager's shimmer shader uses too):
//   inputs   location 0 = vertex colour (tint and alpha), location 1 = texture coordinate
//   sampler  set 2, binding 0 = the picture SDL draws, binding 1 = normal map, binding 2 = mask
//   uniforms set 3, binding 0 = Params (below), one buffer
//
// The model: lights are fixed in the world (the renderer gives their directions in screen space, turned by the camera),
// the normals of a part are turned with the part, so the lighting stays where the lights are while the part moves.
//   body = ambient + sum( light colour * body intensity * max(n . L, 0) )          multiplies the picture
//   rim  = sum( light colour * rim intensity * max(n . L, 0)^rimPower )            where the mask's red channel is set, the picture
//          turns into the colour of the rim (the strongest channel of the sum, capped at 1, is how far), so a rim of 1.4 is a solid line
//          of the light's own colour and does not wash out to white
// The saturation (rim.y) is applied to the picture before the body is multiplied in; the rim colours are not touched by it.
// The mask (red = outline) keeps the rim to the edges and inner outlines, which is what makes the thin coloured lines.
#version 450

#ifdef RIG_GL_TEST
#define SAMPLER(b) layout(binding = b) uniform sampler2D
#define PARAMS layout(std140, binding = 0) uniform
#else
#define SAMPLER(b) layout(set = 2, binding = b) uniform sampler2D
#define PARAMS layout(std140, set = 3, binding = 0) uniform
#endif

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_uv;
layout(location = 0) out vec4 o_color;

SAMPLER(0) u_texture;
SAMPLER(1) u_normal;
SAMPLER(2) u_mask;

PARAMS Params
{
    vec4 q;              // the part's orientation on the screen: xy = where its x axis points, zw = where its y axis points
    vec4 ambient;        // rgb
    vec4 lightDir[4];    // xyz = direction TO the light (x right, y down, z towards the viewer), w = 1 when the light is on
    vec4 lightColor[4];  // rgb
    vec4 lightParams[4]; // x = body intensity, y = rim intensity
    vec4 rim;            // x = rim power, y = saturation of the picture (1 = as drawn, 0 = grey)
} u;

void main()
{
    vec4 base = texture(u_texture, v_uv) * v_color;
    base.rgb = mix(vec3(dot(base.rgb, vec3(0.299, 0.587, 0.114))), base.rgb, u.rim.y);

    // the normal map: green points up in the map, y points down on the screen
    vec3 t = texture(u_normal, v_uv).xyz * 2.0 - 1.0;
    t = vec3(t.x, -t.y, t.z);

    // turn the normal with the part (rotation, and a mirror when the part is mirrored)
    vec2 nxy = vec2(u.q.x * t.x + u.q.z * t.y, u.q.y * t.x + u.q.w * t.y);
    vec3 n = normalize(vec3(nxy, max(t.z, 0.0001)));

    float rimMask = texture(u_mask, v_uv).r;

    vec3 body = u.ambient.rgb;
    vec3 rim = vec3(0.0);
    for (int i = 0; i < 4; i++)
    {
        if (u.lightDir[i].w > 0.5)
        {
            float ndl = max(dot(n, normalize(u.lightDir[i].xyz)), 0.0);
            body += u.lightColor[i].rgb * (u.lightParams[i].x * ndl);
            rim += u.lightColor[i].rgb * (u.lightParams[i].y * pow(ndl, u.rim.x));
        }
    }

    // the rim takes the place of the picture: its colour is the hue of the lights, how far it goes is its strongest channel
    float rimStrength = max(rim.r, max(rim.g, rim.b));
    vec3 rimColor = rim / max(rimStrength, 0.0001);
    o_color = vec4(mix(base.rgb * body, rimColor, min(rimStrength, 1.0) * rimMask), base.a);
}
