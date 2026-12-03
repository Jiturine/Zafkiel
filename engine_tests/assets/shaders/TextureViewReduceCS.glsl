#version 450 core
// 仅用于验证不同 mip 视图间读写的 2x2 最大值核函数。
layout(local_size_x = 8, local_size_y = 8) in;
uniform sampler2D uSource;
layout(r32f) writeonly uniform image2D uOutput;
void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, imageSize(uOutput)))) return;
    ivec2 size = textureSize(uSource, 0);
    float d = 0.0;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x)
            d = max(d, texelFetch(uSource, min(p * 2 + ivec2(x, y), size - 1), 0).r);
    imageStore(uOutput, p, vec4(d));
}
