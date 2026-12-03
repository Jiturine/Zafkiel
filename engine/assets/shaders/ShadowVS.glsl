#version 450 core

uniform ShadowUBO
{
    mat4 lightViewProjection;
    vec3 lightDirection;
    float lightIntensity;
    vec3 lightColor;
    float shadowNdcMinZ;
    float shadowWorldTexel;
    float shadowDepthRange;
} uShadow;

static uniform MeshObjectUBO
{
    mat4 modelMatrix;
    uint entityID;
    mat4 previousModelMatrix;
    uint previousTransformValid;
} uMeshObject;

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec4 a_Tangent;
// 顶点缓冲使用 MeshVertex 的固定交错布局。
// 即使只输出深度的 shader 仅使用位置，也声明全部字段，
// 确保当前反射得到的顶点步长与网格实际步长一致。
layout(location = 3) in vec2 a_TexCoord0;
layout(location = 4) in vec2 a_TexCoord1;
layout(location = 5) in vec2 a_TexCoord2;
layout(location = 6) in vec2 a_TexCoord3;
layout(location = 0) out vec2 v_TexCoord0;
layout(location = 1) out vec2 v_TexCoord1;
layout(location = 2) out vec2 v_TexCoord2;
layout(location = 3) out vec2 v_TexCoord3;

void main()
{
    gl_Position = uShadow.lightViewProjection * uMeshObject.modelMatrix * vec4(a_Position, 1.0);
    v_TexCoord0 = a_TexCoord0;
    v_TexCoord1 = a_TexCoord1;
    v_TexCoord2 = a_TexCoord2;
    v_TexCoord3 = a_TexCoord3;
}
