// The glow's downsample (design 0026, D3): Jimenez's 13 taps, for Call of Duty: Advanced
// Warfare, from a level to one half its size. On the first, each group of taps is weighted
// by 1 / (1 + its luminance), Karis's average, so that a lone bright cell moving from pixel
// to pixel doesn't flicker its halo.
#version 450

layout(set = 2, binding = 0) uniform sampler2D source;

layout(set = 3, binding = 0, std140) uniform Down
{
    vec4 target; // this level's width and height in pixels, then the source's texel size
    vec4 first; // 1 on the first downsample, for Karis's average
} u;

layout(location = 0) out vec4 colour;

vec3 at(vec2 uv, float x, float y)
{
    return texture(source, uv + vec2(x, y) * u.target.zw).rgb;
}

float karis(vec3 c)
{
    return 1.0 / (1.0 + dot(c, vec3(0.2126, 0.7152, 0.0722)));
}

void main()
{
    const vec2 uv = gl_FragCoord.xy / u.target.xy;
    const vec3 a = at(uv, -2.0, -2.0);
    const vec3 b = at(uv, 0.0, -2.0);
    const vec3 c = at(uv, 2.0, -2.0);
    const vec3 d = at(uv, -2.0, 0.0);
    const vec3 e = at(uv, 0.0, 0.0);
    const vec3 f = at(uv, 2.0, 0.0);
    const vec3 g = at(uv, -2.0, 2.0);
    const vec3 h = at(uv, 0.0, 2.0);
    const vec3 i = at(uv, 2.0, 2.0);
    const vec3 j = at(uv, -1.0, -1.0);
    const vec3 k = at(uv, 1.0, -1.0);
    const vec3 l = at(uv, -1.0, 1.0);
    const vec3 m = at(uv, 1.0, 1.0);
    if (u.first.x < 0.5) {
        colour = vec4(e * 0.125 + (a + c + g + i) * 0.03125 + (b + d + f + h) * 0.0625
                              + (j + k + l + m) * 0.125,
                      1.0);
        return;
    }
    // Five groups: four corners of four taps, an eighth each, and the middle's, a half.
    const vec3 g0 = (a + b + d + e) * 0.25;
    const vec3 g1 = (b + c + e + f) * 0.25;
    const vec3 g2 = (d + e + g + h) * 0.25;
    const vec3 g3 = (e + f + h + i) * 0.25;
    const vec3 g4 = (j + k + l + m) * 0.25;
    const float k0 = 0.125 * karis(g0);
    const float k1 = 0.125 * karis(g1);
    const float k2 = 0.125 * karis(g2);
    const float k3 = 0.125 * karis(g3);
    const float k4 = 0.5 * karis(g4);
    colour = vec4((g0 * k0 + g1 * k1 + g2 * k2 + g3 * k3 + g4 * k4) / (k0 + k1 + k2 + k3 + k4),
                  1.0);
}
