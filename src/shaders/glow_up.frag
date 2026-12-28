// The glow's upsample (design 0026, D3): the level below, half this one's size, through a
// 3 × 3 tent, added to this level's own downsample at its weight. So each level adds a
// halo of its size, and the sum is near and strong, and far and faint.
#version 450

layout(set = 2, binding = 0) uniform sampler2D lower;
layout(set = 2, binding = 1) uniform sampler2D here;

layout(set = 3, binding = 0, std140) uniform Up
{
    vec4 target; // this level's width and height in pixels, then the lower level's texel size
    vec4 weight; // this level's weight
} u;

layout(location = 0) out vec4 colour;

vec3 below(vec2 uv, float x, float y)
{
    return texture(lower, uv + vec2(x, y) * u.target.zw).rgb;
}

void main()
{
    const vec2 uv = gl_FragCoord.xy / u.target.xy;
    const vec3 tent = (below(uv, 0.0, 0.0) * 4.0
                       + (below(uv, 0.0, -1.0) + below(uv, -1.0, 0.0) + below(uv, 1.0, 0.0)
                          + below(uv, 0.0, 1.0))
                               * 2.0
                       + below(uv, -1.0, -1.0) + below(uv, 1.0, -1.0) + below(uv, -1.0, 1.0)
                       + below(uv, 1.0, 1.0))
            / 16.0;
    colour = vec4(tent + u.weight.x * texture(here, uv).rgb, 1.0);
}
