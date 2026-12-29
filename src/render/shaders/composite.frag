// The composite (design 0019, D3): the cell image, at one pixel a cell, drawn at the
// camera's scale, offset and turn, through sharp bilinear filtering, so cells stay crisp at
// any scale and offset. It draws into the scene, lit and not yet toned, and the cells' own
// glow into a second target, for the glow's passes (design 0026, D1, D2), and the kept
// flame image over both, smoothly, as one body (design 0027, D1), with the medium the cells
// are in mixed over them before (design 0031), and the clouds over that (design 0036).
// Where a cell and the back behind it are air, the backdrops are drawn behind it, far to
// near, lit by the ambient light (design 0042).
// SDL's GPU API
// puts a fragment shader's samplers in set 2 and its uniform buffers in set 3.
#version 450

// The cells' colours, with each one's haze in alpha (design 0021, D4).
layout(set = 2, binding = 0) uniform sampler2D cells;
// The light (design 0020, D8): its colour, and in alpha from 0.5 to 1 for a cell seen, by
// how well (design 0021, D6), 0.5 for one remembered, 0 for one unknown.
layout(set = 2, binding = 1) uniform sampler2D light;
// What each cell gives off, where it is seen (design 0026, D2).
layout(set = 2, binding = 2) uniform sampler2D glow;
// Where each cell is looked up instead, (dx + 1) + 3 × (dy + 1) over 255 (design 0026, D8).
layout(set = 2, binding = 3) uniform sampler2D offsets;
// The flames, kept from frame to frame and fading, in light's units (design 0027, D1, D2).
layout(set = 2, binding = 4) uniform sampler2D flames;
// What covers each cell (design 0031): its colour, lit, times its covering, and its covering.
layout(set = 2, binding = 5) uniform sampler2D medium;
// The clouds, blurred (design 0036, D1): the mean over the 5 × 5 cells round each of the
// gases' lit colours times their coverings, and of their coverings; and how much of those
// cells is gas. And the cloud image as World::shown gave it, −1 in alpha where a cloud
// doesn't lie (D4).
layout(set = 2, binding = 6) uniform sampler2D cloud_sum;
layout(set = 2, binding = 7) uniform sampler2D cloud_count;
layout(set = 2, binding = 8) uniform sampler2D cloud_cells;
// The backdrops' pictures (design 0042, D5), with a sampler that repeats.
layout(set = 2, binding = 9) uniform sampler2D backdrop0;
layout(set = 2, binding = 10) uniform sampler2D backdrop1;
layout(set = 2, binding = 11) uniform sampler2D backdrop2;
layout(set = 2, binding = 12) uniform sampler2D backdrop3;

// How much of the cells round a texel must be gas for a cloud to begin, and for it to be
// whole (design 0036, D3).
const float cloud_begins = 0.05;
const float cloud_whole = 0.4;

layout(set = 3, binding = 0, std140) uniform Composite
{
    vec4 screen; // the target's width and height in pixels, then 1 / scale, and scale
    vec4 view; // the cell image's origin in cells, then the view's centre (with shake)
    vec4 turn; // cos and sin of the turn, then the world's width and height in cells
    vec4 image; // the cell image texture's width and height in texels, then the cells in it
    vec4 outside; // the colour beyond the world's edges
    vec4 ambient; // the world's ambient light (design 0021, D4)
    vec4 memory; // how remembered cells are dimmed and greyed (design 0026, D7)
    vec4 memory_tint; // and tinted
    vec4 backdrop_count; // how many backdrops are drawn (design 0042)
    // For each: its `at` and `scroll`; its picture's size in cells and whether it repeats
    // along x and y; its area, x0, y0, x1 + 1, y1 + 1; its tint, and its texel in w.
    vec4 backdrop[16];
} u;

// Where the offsets image's bit 7 is set, the backdrops show (design 0042).
const float open_bit = 128.0;

layout(location = 0) out vec4 scene;
layout(location = 1) out vec4 given;

// Where a texel is sampled from, kept to the cells drawn into the image.
vec2 inside(vec2 texel)
{
    return clamp(texel, vec2(0.5), u.image.zw - 0.5) / u.image.xy;
}

// `image` at `texel`, filtered by a cubic B-spline over the 4 × 4 cells round it, from four
// bilinear samples, so that it is smooth at any scale: memory's edge (design 0026, D7) and
// the flames' body (design 0027, D1).
vec4 smooth_at(sampler2D image, vec2 texel)
{
    const vec2 p = texel - 0.5;
    const vec2 i = floor(p);
    const vec2 f = p - i;
    const vec2 f2 = f * f;
    const vec2 f3 = f2 * f;
    const vec2 w0 = (1.0 - 3.0 * f + 3.0 * f2 - f3) / 6.0;
    const vec2 w1 = (4.0 - 6.0 * f2 + 3.0 * f3) / 6.0;
    const vec2 w2 = (1.0 + 3.0 * f + 3.0 * f2 - 3.0 * f3) / 6.0;
    const vec2 w3 = f3 / 6.0;
    const vec2 g0 = w0 + w1;
    const vec2 g1 = w2 + w3;
    const vec2 h0 = i - 0.5 + w1 / g0;
    const vec2 h1 = i + 1.5 + w3 / g1;
    return g0.y * (g0.x * texture(image, inside(vec2(h0.x, h0.y)))
                   + g1.x * texture(image, inside(vec2(h1.x, h0.y))))
            + g1.y * (g0.x * texture(image, inside(vec2(h0.x, h1.y)))
                      + g1.x * texture(image, inside(vec2(h1.x, h1.y))));
}

// A backdrop's picture at `p`, in its pixels, through sharp bilinear filtering as the cells
// are, at `scale` screen pixels a pixel.
vec4 picture(int k, vec2 p, vec2 size, float scale)
{
    const vec2 whole = floor(p);
    const vec2 from_centre = fract(p) - 0.5;
    const float flat_part = 0.5 - 0.5 / max(scale, 1.0);
    const vec2 f = (from_centre - clamp(from_centre, -flat_part, flat_part)) * max(scale, 1.0)
            + 0.5;
    const vec2 uv = (whole + f) / size;
    if (k == 0)
        return texture(backdrop0, uv);
    if (k == 1)
        return texture(backdrop1, uv);
    if (k == 2)
        return texture(backdrop2, uv);
    return texture(backdrop3, uv);
}

// `under`, with the backdrops drawn over it far to near at world point `cell` (design
// 0042, D6, D7). A backdrop's corner is at its `at` when the camera looks there, and it
// takes `scroll` of the camera's motion: q = (cell − at) − (centre − at) × (1 − scroll).
vec3 behind(vec3 under, vec2 cell)
{
    const int n = int(u.backdrop_count.x + 0.5);
    for (int k = 0; k < n; ++k) {
        const vec4 place = u.backdrop[4 * k];
        const vec4 size = u.backdrop[4 * k + 1];
        const vec4 area = u.backdrop[4 * k + 2];
        const vec4 tint = u.backdrop[4 * k + 3];
        if (any(lessThan(cell, area.xy)) || any(greaterThanEqual(cell, area.zw)))
            continue;
        vec2 q = (cell - place.xy) - (u.view.zw - place.xy) * (1.0 - place.zw);
        // Where it doesn't repeat, nothing past its edges.
        if ((size.z < 0.5 && (q.x < 0.0 || q.x >= size.x))
            || (size.w < 0.5 && (q.y < 0.0 || q.y >= size.y)))
            continue;
        q = mod(q, size.xy);
        const vec2 pixels = size.xy / tint.w;
        const vec4 c = picture(k, q / tint.w, pixels, u.screen.w * tint.w);
        under = mix(under, c.rgb * u.ambient.rgb * tint.rgb, c.a);
    }
    return under;
}

void main()
{
    // The cell under this pixel: the view's turn is clockwise on screen, so turn back.
    const vec2 d = (gl_FragCoord.xy - 0.5 * u.screen.xy) * u.screen.z;
    const vec2 cell = u.view.zw
            + vec2(d.x * u.turn.x + d.y * u.turn.y, -d.x * u.turn.y + d.y * u.turn.x);
    scene = vec4(u.outside.rgb, 1.0);
    given = vec4(0.0, 0.0, 0.0, 1.0);
    if (any(lessThan(cell, vec2(0.0))) || any(greaterThanEqual(cell, u.turn.zw)))
        return;
    const vec2 place = cell - u.view.xy;
    // Heat shimmer (design 0026, D8): the cell is looked up a whole cell away.
    const ivec2 at = ivec2(clamp(floor(place), vec2(0.0), u.image.zw - 1.0));
    const float coded = floor(texelFetch(offsets, at, 0).r * 255.0 + 0.5);
    const bool open = coded >= open_bit;
    const float code = open ? coded - open_bit : coded;
    const vec2 shift = vec2(mod(code, 3.0), floor(code / 3.0)) - 1.0;
    const vec2 texel = place + shift;
    // Sharp bilinear: blend only the pixels that straddle two cells.
    const vec2 whole = floor(texel);
    const vec2 from_centre = fract(texel) - 0.5;
    const float flat_part = 0.5 - 0.5 / max(u.screen.w, 1.0);
    const vec2 f = (from_centre - clamp(from_centre, -flat_part, flat_part)) * max(u.screen.w, 1.0)
            + 0.5;
    // Not past the world's last cell: beyond it the texture holds nothing drawn.
    const vec2 uv = inside(whole + f);
    const vec4 c = texture(cells, uv);
    const vec4 l = texture(light, uv);
    // Seen cells are lit, and their haze glows with the light above the ambient (design
    // 0021, D4); remembered ones are dimmed, greyed and tinted (out of view on a lit floor,
    // lit first: design 0020, D7); unknown ones are black.
    const vec3 above = max(l.rgb - u.ambient.rgb, vec3(0.0));
    vec3 lit = c.rgb * l.rgb + c.a * above;
    vec3 shown = c.rgb * l.rgb;
    // Behind an open cell, the backdrops, under its haze; remembered as it is (D8).
    if (open && u.backdrop_count.x > 0.5) {
        shown = behind(shown, cell);
        lit = shown + c.a * above;
    }
    const float grey = dot(shown, vec3(0.2126, 0.7152, 0.0722));
    const vec3 remembered = mix(shown, vec3(grey), u.memory.y) * u.memory.x * u.memory_tint.rgb;
    // The memory's edge doesn't shimmer: it is filtered where the pixel is.
    const float a = smooth_at(light, place).a;
    const float seen = clamp(a * 2.0 - 1.0, 0.0, 1.0);
    const float known = clamp(a * 2.0, 0.0, 1.0);
    // The medium over the cells and the bodies in it, smoothly, already lit, and
    // remembered as the cells are (design 0031, D3).
    const vec4 m = smooth_at(medium, place);
    const float m_grey = dot(m.rgb, vec3(0.2126, 0.7152, 0.0722));
    const vec3 m_remembered =
            mix(m.rgb, vec3(m_grey), u.memory.y) * u.memory.x * u.memory_tint.rgb;
    vec3 base = mix(remembered, lit, seen) * (1.0 - m.a) + mix(m_remembered, m.rgb, seen);
    // The clouds over that (design 0036): where enough of the cells round are gas, the
    // gases' mean colour, by their mean covering, over open cells (D4) that are seen.
    const vec4 cs = smooth_at(cloud_sum, place);
    const float amount = smooth_at(cloud_count, place).r;
    if (cs.a > 1e-4 && amount > 1e-4 && texelFetch(cloud_cells, at, 0).a > -0.5) {
        const float k = smoothstep(cloud_begins, cloud_whole, amount) * min(cs.a / amount, 1.0)
                * seen;
        base = mix(base, cs.rgb / cs.a, k);
    }
    // The flames are drawn over what is there, hiding it where they cover it, so smoke in
    // a flame doesn't show through (design 0027, D1, D5); and added to the glow's source,
    // so the halo follows their body (D4). A lone flame cell's B-spline covers less than
    // half its cell: twice that is whole.
    const vec4 flame = smooth_at(flames, place);
    const float covered = clamp(flame.a * 2.0, 0.0, 1.0);
    scene = vec4(base * known * (1.0 - covered) + flame.rgb, 1.0);
    given = vec4(texture(glow, uv).rgb + flame.rgb, 1.0);
}
