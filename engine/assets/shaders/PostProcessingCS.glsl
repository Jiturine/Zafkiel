#version 450 core

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

uniform sampler2D uScreenTexture;
layout(rgba8) writeonly uniform image2D uOutputTexture;

void main()
{
    ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
    ivec2 outputSize = imageSize(uOutputTexture);
    if (any(greaterThanEqual(pixel, outputSize)))
        return;

    vec3 hdrColor = texelFetch(uScreenTexture, pixel, 0).rgb;
    vec3 mapped = hdrColor / (hdrColor + vec3(1.0));
    mapped = pow(mapped, vec3(1.0 / 2.2));
    imageStore(uOutputTexture, pixel, vec4(mapped, 1.0));
}
