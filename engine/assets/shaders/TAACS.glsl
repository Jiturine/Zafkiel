#version 450 core
layout(local_size_x = 8, local_size_y = 8) in;
uniform GlobalUBO {
    vec3 viewPos;
    mat4 viewMatrix;
    mat4 projectionMatrix;
    mat4 viewProjectionMatrix;
    mat4 previousViewProjectionMatrix;
    mat4 previousViewMatrix;
} uGlobal;
uniform TAAUBO { uint historyValid; uint stationaryCamera; vec4 jitterDelta; } uTAA;
uniform sampler2D uCurrent;
uniform sampler2D uPosition;
uniform sampler2D uMotion;
uniform sampler2D uHistory;
layout(rgba16f) writeonly uniform image2D uOutput;
vec4 ReadMotion(ivec2 p, ivec2 size)
{
    // 空白 GBuffer 的位置 alpha 为零。纯色背景在相机静止时只需抵消采样抖动，
    // 由 TAA 自己补充这项信息，不依赖额外的天空或背景 Pass。
    if (texelFetch(uPosition, p, 0).w == 0.0)
        return vec4(uTAA.jitterDelta.xy / vec2(size), -1.0, uTAA.stationaryCamera != 0u ? 1.0 : 0.0);
    return texelFetch(uMotion, p, 0);
}
bool MatchesDepth(float oldDepth, vec4 motion)
{
    return motion.z < 0.0 ? oldDepth < 0.0 : oldDepth >= 0.0 &&
        abs(oldDepth - motion.z) < max(0.05, motion.z * 0.02);
}
void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    ivec2 size = imageSize(uOutput);
    if (any(greaterThanEqual(p, size))) return;
    vec3 current = texelFetch(uCurrent, p, 0).rgb;
    vec4 motion = ReadMotion(p, size);
    bool background = motion.z < 0.0;
    float depth = background ? -1.0 : max(-(uGlobal.viewMatrix * vec4(texelFetch(uPosition, p, 0).xyz, 1)).z, 0.0);
    // 静止物体的轮廓会因采样抖动而改变像素覆盖率，这不等于遮挡关系发生变化。
    // 只有相机静止，且整个邻域的运动信息都有效并表明物体静止时，才允许跨表面积累历史。
    // 对于移动或新出现的几何体，仍必须严格按深度剔除不匹配的历史。
    bool stationaryNeighborhood = uTAA.stationaryCamera != 0u;
    bool coverageBoundary = false;
    for (int y=-1; y<=1; ++y)
        for (int x=-1; x<=1; ++x)
        {
            ivec2 q = clamp(p+ivec2(x,y),ivec2(0),size-1);
            vec4 neighborMotion = ReadMotion(q,size);
            stationaryNeighborhood = stationaryNeighborhood && neighborMotion.w > 0.5 &&
                length(neighborMotion.xy*vec2(size)-uTAA.jitterDelta.xy) < 0.01;
            float neighborDepth = max(-(uGlobal.viewMatrix * vec4(texelFetch(uPosition,q,0).xyz,1)).z,0.0);
            coverageBoundary = coverageBoundary || (neighborMotion.z < 0.0) != background ||
                (!background && neighborMotion.z >= 0.0 && abs(neighborDepth-depth) > max(0.05,depth*0.02));
        }
    bool accumulateCoverage = stationaryNeighborhood && coverageBoundary;
    // 将结果重建到固定、未抖动的像素网格上。
    // 投影抖动让光栅化特征偏移 +jitter，因此在 p+jitter 处采样当前图像。
    vec2 currentPixel = vec2(p) + uTAA.jitterDelta.zw;
    ivec2 currentBase = ivec2(floor(currentPixel));
    vec2 currentFraction = fract(currentPixel);
    vec3 reconstructed = vec3(0);
    float reconstructionWeight = 0.0;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x)
        {
            ivec2 q = clamp(currentBase + ivec2(x,y), ivec2(0), size-1);
            // 重建时必须混合轮廓两侧的覆盖率，包括纯色背景。
            // 如果剔除另一侧表面再归一化，就会重新形成抖动的硬边，
            // 而不是得到固定像素网格上的抗锯齿采样结果。
            float weight = (x == 0 ? 1.0-currentFraction.x : currentFraction.x) *
                           (y == 0 ? 1.0-currentFraction.y : currentFraction.y);
            reconstructed += texelFetch(uCurrent,q,0).rgb * weight;
            reconstructionWeight += weight;
        }
    if (reconstructionWeight > 0.001) current = reconstructed / reconstructionWeight;
    vec2 previousUV = (vec2(p) + 0.5 + uTAA.jitterDelta.xy) / vec2(size) - motion.xy;
    vec3 result = current;
    if (uTAA.historyValid != 0u && motion.w > 0.5 && (background || motion.z > 0.0) &&
        all(greaterThanEqual(previousUV, vec2(0))) && all(lessThan(previousUV, vec2(1))))
    {
        // 对双线性采样的每个采样点分别检查表面是否匹配，
        // 不能只验证一个深度，就把前景和背景颜色一起插值。
        vec2 historyPixel = previousUV * vec2(size) - 0.5;
        ivec2 base = ivec2(floor(historyPixel));
        vec2 fraction = fract(historyPixel);
        vec3 historyColor = vec3(0);
        float historyWeight = 0.0;
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 2; ++x)
            {
                ivec2 q = clamp(base + ivec2(x,y), ivec2(0), size - 1);
                vec4 tap = texelFetch(uHistory, q, 0);
                float weight = (x == 0 ? 1.0-fraction.x : fraction.x) *
                               (y == 0 ? 1.0-fraction.y : fraction.y);
                if (accumulateCoverage || MatchesDepth(tap.a, motion))
                { historyColor += tap.rgb * weight; historyWeight += weight; }
            }
        if (historyWeight > 0.001)
        {
            vec3 lower = current, upper = current;
            for (int y = -1; y <= 1; ++y)
                for (int x = -1; x <= 1; ++x)
                {
                    vec3 sampleColor = texelFetch(uCurrent, clamp(p + ivec2(x,y), ivec2(0), size - 1), 0).rgb;
                    lower = min(lower, sampleColor); upper = max(upper, sampleColor);
                }
            vec3 oldColor = clamp(historyColor / historyWeight, lower, upper);
            // 相机抖动只是采样位置变化，不是物体的真实运动。
            float speed = length(motion.xy * vec2(size) - uTAA.jitterDelta.xy);
            float currentWeight = mix(0.1, 0.5, clamp(speed / 16.0, 0.0, 1.0));
            result = mix(oldColor, current, currentWeight);
        }
    }
    imageStore(uOutput, p, vec4(result, depth));
}
