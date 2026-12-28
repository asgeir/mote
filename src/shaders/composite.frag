// The composite (design 0019, D3): the cell image, at one pixel a cell, drawn to the window
// at the camera's scale, offset and turn, through sharp bilinear filtering, so cells stay
// crisp at any scale and offset; then a fade's or flash's colour over it. SDL's GPU API
// puts a fragment shader's samplers in set 2 and its uniform buffers in set 3.
#version 450

// The cells' colours, with each one's haze in alpha (design 0021, D4).
layout(set = 2, binding = 0) uniform sampler2D cells;
// The light (design 0020, D8): its colour, and in alpha from 0.5 to 1 for a cell seen, by
// how well (design 0021, D6), 0.5 for one remembered, 0 for one unknown.
layout(set = 2, binding = 1) uniform sampler2D light;

layout(set = 3, binding = 0, std140) uniform Composite
{
    vec4 screen; // the target's width and height in pixels, then 1 / scale, and scale
    vec4 view; // the cell image's origin in cells, then the view's centre (with shake)
    vec4 turn; // cos and sin of the turn, then the world's width and height in cells
    vec4 image; // the cell image texture's width and height in texels, then the cells in it
    vec4 overlay; // a fade's or flash's colour, and its alpha
    vec4 outside; // the colour beyond the world's edges
    vec4 ambient; // the world's ambient light (design 0021, D4)
} u;

// Design 0021, D3: the lit colour as it is up to a luminance of 0.8, and compressed above,
// towards 1, all three channels together so that its hue stays.
vec3 tone(vec3 c)
{
    const float y = dot(c, vec3(0.2126, 0.7152, 0.0722));
    if (y <= 0.8)
        return c;
    const float mapped = 0.8 + 0.2 * (y - 0.8) / (y - 0.6);
    const vec3 toned = c * (mapped / y);
    // A channel still above 1 takes the others down with it, rather than clipping alone.
    return toned / max(1.0, max(toned.r, max(toned.g, toned.b)));
}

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
        // Seen cells are lit, and their haze glows with the light above the ambient
        // (design 0021, D4); remembered ones are dimmed and greyed (out of view on a lit
        // floor, lit first: D7); unknown ones are black.
        const vec3 above = max(l.rgb - u.ambient.rgb, vec3(0.0));
        const vec3 lit = tone(c.rgb * l.rgb + c.a * above);
        const vec3 shown = c.rgb * l.rgb;
        const float grey = dot(shown, vec3(0.2126, 0.7152, 0.0722));
        const vec3 remembered = mix(shown, vec3(grey), 0.6) * 0.35;
        // How well seen, and whether known, softened over the cells round it (D8).
        const vec2 step = 1.0 / u.image.xy;
        const vec2 middle = clamp(texel, vec2(0.5), u.image.zw - 0.5) * step;
        float sum = 0.0;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx)
                sum += texture(light, clamp(middle + vec2(dx, dy) * step, 0.5 * step,
                                            (u.image.zw - 0.5) * step)).a;
        }
        const float a = sum / 9.0;
        const float seen = clamp(a * 2.0 - 1.0, 0.0, 1.0);
        const float known = clamp(a * 2.0, 0.0, 1.0);
        c = vec4(mix(remembered, lit, seen) * known, 1.0);
    }
    colour = vec4(mix(c.rgb, u.overlay.rgb, u.overlay.a), 1.0);
}
