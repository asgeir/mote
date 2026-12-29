// A cloud's blur across (design 0036, D1): for each texel, the gas cells among the 5 on
// its row, from the cloud image at a texel a cell. Into one target, their lit colours
// times their coverings and their coverings, summed; into the other, how many there are.
// A cell with no gas has 0 in alpha, and one a cloud doesn't cover −1: neither counts.
#version 450

// The cloud image, from World::shown.
layout(set = 2, binding = 0) uniform sampler2D cloud;

layout(set = 3, binding = 0, std140) uniform Blur
{
    vec4 size; // the cells drawn into the image, across and down
} u;

layout(location = 0) out vec4 sum;
layout(location = 1) out vec4 count;

void main()
{
    const ivec2 at = ivec2(gl_FragCoord.xy);
    const ivec2 drawn = ivec2(u.size.xy);
    vec4 s = vec4(0.0);
    float n = 0.0;
    for (int dx = -2; dx <= 2; ++dx) {
        const ivec2 p = at + ivec2(dx, 0);
        if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, drawn)))
            continue;
        const vec4 c = texelFetch(cloud, p, 0);
        if (c.a > 0.0) {
            s += c;
            n += 1.0;
        }
    }
    sum = s;
    count = vec4(n, 0.0, 0.0, 1.0);
}
