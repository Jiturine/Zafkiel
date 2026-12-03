#version 450 core
// 仅用于纹理视图与子资源状态测试的复制核函数。
layout(local_size_x = 8, local_size_y = 8) in;
uniform sampler2D uSource;
layout(r32f) writeonly uniform image2D uOutput;
void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, imageSize(uOutput)))) return;
    imageStore(uOutput, p, vec4(texelFetch(uSource, p, 0).r));
}
