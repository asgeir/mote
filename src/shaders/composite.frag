// The composite (design 0019, D3): the cell image, at one pixel a cell, drawn to the window
// at the camera's scale, offset and turn, through sharp bilinear filtering, so cells stay
// crisp at any scale and offset; then a fade's or flash's colour over it. SDL's GPU API
// puts a fragment shader's samplers in set 2 and its uniform buffers in set 3.
#version 450

layout(set = 2, binding = 0) uniform sampler2D cells;
// The light (design 0020, D8): its colour, and in alpha 1 for a cell seen, 0.5 for one
// remembered, 0 for one unknown.
layout(set = 2, binding = 1) uniform sampler2D light;

layout(set = 3, binding = 0, std140) uniform Composite
{
    vec4 screen; // the target's width and height in pixels, then 1 / scale, and scale
    vec4 view; // the cell image's origin in cells, then the view's centre (with shake)
    vec4 turn; // cos and sin of the turn, then the world's width and height in cells
    vec4 image; // the cell image texture's width and height in texels, then the cells in it
    vec4 overlay; // a fade's or flash's colour, and its alpha
    vec4 outside; // the colour beyond the world's edges
} u;

layout(location = 0) out vec4 colour;

void main()
{
    // The cell under this pixel: the view's turn is clockwise on screen, so turn back.
    const vec2 d = (gl_FragCoord.xy - 0.5 * u.screen.xy) * u.screen.z;
    const vec2 cell = u.view.zw
            + vec2(d.x * u.turn.x + d.y * u.turn.y, -d.x * u.turn.y + d.y * u.turn.x);
    vec4 c = u.outside;
    if (all(greaterThanEqual(cell, vec2(0.0))) && all(lessThan(cell, u.turn.zw))) {
        // Sharp bilinear: blend only the pixels that straddle two cells.
        const vec2 texel = cell - u.view.xy;
        const vec2 whole = floor(texel);
        const vec2 from_centre = fract(texel) - 0.5;
        const float flat_part = 0.5 - 0.5 / max(u.screen.w, 1.0);
        const vec2 f = (from_centre - clamp(from_centre, -flat_part, flat_part))
                        * max(u.screen.w, 1.0)
                + 0.5;
        // Not past the world's last cell: beyond it the texture holds nothing drawn.
        const vec2 at = clamp(whole + f, vec2(0.5), u.image.zw - 0.5) / u.image.xy;
        c = texture(cells, at);
        const vec4 l = texture(light, at);
        // Seen cells are lit; remembered ones dimmed and greyed; unknown ones black.
        const vec3 lit = c.rgb * l.rgb;
        const float grey = dot(c.rgb, vec3(0.2126, 0.7152, 0.0722));
        const vec3 remembered = mix(c.rgb, vec3(grey), 0.6) * 0.35;
        const float seen = clamp(l.a * 2.0 - 1.0, 0.0, 1.0);
        const float known = clamp(l.a * 2.0, 0.0, 1.0);
        c = vec4(mix(remembered, lit, seen) * known, 1.0);
    }
    colour = vec4(mix(c.rgb, u.overlay.rgb, u.overlay.a), 1.0);
}
