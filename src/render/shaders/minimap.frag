// The minimap (design 0078, D2, D3): its picture, a texel a block, in a frame, with the
// player's dot; in the whole view, the game dimmed round it. A texel's alpha says how its
// block is known: 1 seen in the last tick, 0.5 remembered, drawn as memory is in the view,
// 0 never seen. Texels are fetched, not filtered, so blocks stay crisp.
#version 450

layout(set = 2, binding = 0) uniform sampler2D map;

layout(set = 3, binding = 0, std140) uniform Minimap
{
    vec4 rect; // where the frame is, in the target's pixels: x, y, width, height
    vec4 view; // the texel at the inside's top left, texels a pixel, the border's pixels
    vec4 picture; // the picture's width and height in texels; 1 to dim outside the frame
    vec4 marker; // the player's dot, in the target's pixels, and its radius; 0 for none
    vec4 marker_colour;
    vec4 memory; // how remembered blocks are dimmed and greyed (design 0026, D7)
    vec4 memory_tint; // and tinted
} u;

layout(location = 0) out vec4 colour;

const vec4 frame = vec4(0.55, 0.50, 0.42, 1.0);
const vec4 unknown = vec4(0.02, 0.02, 0.03, 0.85);

void main()
{
    const vec2 p = gl_FragCoord.xy;
    const vec2 local = p - u.rect.xy;
    if (any(lessThan(local, vec2(0.0))) || any(greaterThanEqual(local, u.rect.zw))) {
        if (u.picture.z < 0.5)
            discard;
        colour = vec4(0.0, 0.0, 0.0, 0.66); // the whole view: the game dimmed
        return;
    }
    const float border = u.view.w;
    if (any(lessThan(local, vec2(border))) || any(greaterThanEqual(local, u.rect.zw - border))) {
        colour = frame;
        return;
    }
    if (u.marker.z > 0.0) {
        const float d = distance(p, u.marker.xy);
        if (d < u.marker.z) {
            colour = vec4(u.marker_colour.rgb, 1.0);
            return;
        }
        if (d < u.marker.z * 1.6) {
            colour = vec4(0.0, 0.0, 0.0, 1.0); // an outline against a bright map
            return;
        }
    }
    const ivec2 t = ivec2(floor(u.view.xy + (local - border) * u.view.z));
    if (any(lessThan(t, ivec2(0))) || any(greaterThanEqual(t, ivec2(u.picture.xy)))) {
        colour = unknown;
        return;
    }
    const vec4 c = texelFetch(map, t, 0);
    if (c.a < 0.25) {
        colour = unknown;
        return;
    }
    vec3 rgb = c.rgb;
    if (c.a < 0.75) {
        const float grey = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
        rgb = mix(rgb, vec3(grey), u.memory.y) * u.memory.x * u.memory_tint.rgb;
    }
    colour = vec4(rgb, 1.0);
}
