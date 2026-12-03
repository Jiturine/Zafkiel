#version 450 core

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec4 a_Tangent;
layout(location = 3) in vec2 a_TexCoord0;
layout(location = 4) in vec2 a_TexCoord1;
layout(location = 5) in vec2 a_TexCoord2;
layout(location = 6) in vec2 a_TexCoord3;

static uniform GlobalUBO
{
    vec3 viewPos;
    mat4 viewMatrix;
    mat4 projectionMatrix;
    mat4 viewProjectionMatrix;
    mat4 previousViewProjectionMatrix;
    mat4 previousViewMatrix;
} uGlobal;

static uniform MeshObjectUBO
{
    mat4 modelMatrix;
    uint entityID;
    mat4 previousModelMatrix;
    uint previousTransformValid;
} uMeshObject;

layout(location = 0) out vec3 v_FragPos;
layout(location = 1) out vec3 v_Normal;
layout(location = 2) out vec2 v_TexCoord0;
layout(location = 3) flat out uint v_EntityID;
layout(location = 4) out vec3 v_Tangent;
layout(location = 5) out vec3 v_Bitangent;
layout(location = 6) out vec2 v_TexCoord1;
layout(location = 7) out vec2 v_TexCoord2;
layout(location = 8) out vec2 v_TexCoord3;
layout(location = 9) out vec4 v_CurrentClip;
layout(location = 10) out vec4 v_PreviousClip;
layout(location = 11) out float v_PreviousDepth;
layout(location = 12) flat out uint v_PreviousValid;

void main()
{
    gl_Position = uGlobal.viewProjectionMatrix * uMeshObject.modelMatrix * vec4(a_Position, 1.0);
    v_CurrentClip = gl_Position;
    vec4 previousWorld = uMeshObject.previousModelMatrix * vec4(a_Position, 1.0);
    v_PreviousClip = uGlobal.previousViewProjectionMatrix * previousWorld;
    v_PreviousDepth = -(uGlobal.previousViewMatrix * previousWorld).z;
    v_PreviousValid = uMeshObject.previousTransformValid;
    v_FragPos = vec4(uMeshObject.modelMatrix * vec4(a_Position, 1.0)).xyz;

    mat3 normalMatrix = transpose(inverse(mat3(uMeshObject.modelMatrix)));
    v_Normal = normalize(normalMatrix * a_Normal);
    v_Tangent = normalize(normalMatrix * a_Tangent.xyz);
    v_Bitangent = normalize(normalMatrix * (cross(a_Normal, a_Tangent.xyz) * a_Tangent.w));

    v_TexCoord0 = a_TexCoord0;
    v_TexCoord1 = a_TexCoord1;
    v_TexCoord2 = a_TexCoord2;
    v_TexCoord3 = a_TexCoord3;
    v_EntityID = uMeshObject.entityID;
}
