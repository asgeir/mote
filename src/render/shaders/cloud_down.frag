// A cloud's blur down (design 0036, D1): the blur across, summed over the 5 texels on a
// column, over the 25 cells of the square, so the sum is a mean, and the count how much
// of the square round the texel is gas, from 0 to 1.
#version 450

layout(set = 2, binding = 0) uniform sampler2D across_sum;
layout(set = 2, binding = 1) uniform sampler2D across_count;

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
    for (int dy = -2; dy <= 2; ++dy) {
        const ivec2 p = at + ivec2(0, dy);
        if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, drawn)))
            continue;
        s += texelFetch(across_sum, p, 0);
        n += texelFetch(across_count, p, 0).r;
    }
    sum = s / 25.0;
    count = vec4(n / 25.0, 0.0, 0.0, 1.0);
}
