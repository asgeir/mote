// The last pass (design 0026, D1): the scene and its glow, times the exposure (D5); a tone
// curve, Khronos PBR Neutral's (D4); saturation, contrast and a tint, and a vignette (D6);
// then a fade's or flash's colour over it (design 0019, D8).
#version 450

layout(set = 2, binding = 0) uniform sampler2D scene;
layout(set = 2, binding = 1) uniform sampler2D bloom;

layout(set = 3, binding = 0, std140) uniform Post
{
    vec4 screen; // the target's width and height in pixels
    vec4 grade; // exposure, glow, saturation, contrast
    vec4 tint;
    vec4 vignette; // strength, where it starts, softness
    vec4 vignette_colour;
    vec4 overlay; // a fade's or flash's colour, and its alpha
} u;

layout(location = 0) out vec4 colour;

// Khronos PBR Neutral, without its toe: colours as they are while no channel reaches
// 0.76, compressed above without a shift of hue, and the brightest taken towards white.
vec3 neutral(vec3 c)
{
    const float start = 0.76;
    const float desaturation = 0.15;
    const float peak = max(c.r, max(c.g, c.b));
    if (peak < start)
        return c;
    const float d = 1.0 - start;
    const float top = 1.0 - d * d / (peak + d - start);
    c *= top / peak;
    const float g = 1.0 - 1.0 / (desaturation * (peak - top) + 1.0);
    return mix(c, vec3(top), g);
}

void main()
{
    const vec2 uv = gl_FragCoord.xy / u.screen.xy;
    vec3 c = texture(scene, uv).rgb + u.grade.y * texture(bloom, uv).rgb;
    c = neutral(c * u.grade.x);
    const float y = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(vec3(y), c, u.grade.z);
    c = (c - 0.5) * u.grade.w + 0.5;
    c *= u.tint.rgb;
    // From 0 at the centre to 1 at a corner.
    const vec2 q = (gl_FragCoord.xy - 0.5 * u.screen.xy) / (0.5 * u.screen.xy);
    const float r = length(q) * 0.70710678;
    const float v = u.vignette.x
            * smoothstep(u.vignette.y, u.vignette.y + max(u.vignette.z, 1e-4), r);
    c = mix(c, u.vignette_colour.rgb, v);
    c = clamp(c, 0.0, 1.0);
    colour = vec4(mix(c, u.overlay.rgb, u.overlay.a), 1.0);
}
