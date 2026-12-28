// The flame image, kept from frame to frame (design 0027, D1): this frame's flame cells,
// added to what was there, faded. Both are at a texel a cell; what was there is read at the
// same cell of the world, so a moving view leaves nothing behind. Alpha is how much flame
// covers the cell, kept the same way, at most 1, so the flame hides what it is in (D5).
#version 450

// This frame's flame cells, from World::shown.
layout(set = 2, binding = 0) uniform sampler2D flames;
// What was kept last frame, from its own origin in the world.
layout(set = 2, binding = 1) uniform sampler2D previous;

layout(set = 3, binding = 0, std140) uniform Keep
{
    vec4 shift; // this image's origin less the previous one's, in cells; the previous one's size
    vec4 fade; // what is left of the previous image after this frame, then the most kept
} u;

layout(location = 0) out vec4 colour;

void main()
{
    const ivec2 at = ivec2(gl_FragCoord.xy);
    const vec4 now = texelFetch(flames, at, 0);
    const ivec2 then = at + ivec2(u.shift.xy);
    vec4 before = vec4(0.0);
    if (all(greaterThanEqual(then, ivec2(0))) && all(lessThan(then, ivec2(u.shift.zw))))
        before = texelFetch(previous, then, 0);
    const vec4 kept = now + before * u.fade.x;
    colour = vec4(min(kept.rgb, vec3(u.fade.y)), min(kept.a, 1.0));
}
