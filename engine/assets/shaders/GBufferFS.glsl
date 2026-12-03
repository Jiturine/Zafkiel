#version 450 core
layout(location = 0) out vec4 gPosition;
layout(location = 1) out vec4 gNormal;
layout(location = 2) out vec4 gAlbedo;
layout(location = 3) out float gMetalness;
layout(location = 4) out float gRoughness;
layout(location = 5) out uint gEntityID;
layout(location = 6) out vec4 gMotion;

layout(location = 0) in vec3 v_FragPos;
layout(location = 1) in vec3 v_Normal;
layout(location = 2) in vec2 v_TexCoord0;
layout(location = 3) flat in uint v_EntityID;
layout(location = 4) in vec3 v_Tangent;
layout(location = 5) in vec3 v_Bitangent;
layout(location = 6) in vec2 v_TexCoord1;
layout(location = 7) in vec2 v_TexCoord2;
layout(location = 8) in vec2 v_TexCoord3;
layout(location = 9) in vec4 v_CurrentClip;
layout(location = 10) in vec4 v_PreviousClip;
layout(location = 11) in float v_PreviousDepth;
layout(location = 12) flat in uint v_PreviousValid;

uniform MaterialUBO
{
    uint diffuseTexCoord;
    uint normalTexCoord;
    uint metalnessTexCoord;
    uint roughnessTexCoord;
    vec4 baseColorFactor;
    vec4 surfaceFactors;
} uMaterial;

uniform sampler2D uDiffuseTexture;
uniform sampler2D uNormalTexture;
uniform sampler2D uMetalnessTexture;
uniform sampler2D uRoughnessTexture;

vec2 GetTexCoord(uint index)
{
    switch (index)
    {
    case 1: return v_TexCoord1;
    case 2: return v_TexCoord2;
    case 3: return v_TexCoord3;
    default: return v_TexCoord0;
    }
}

void main()
{
    vec4 baseColor = texture(uDiffuseTexture, GetTexCoord(uMaterial.diffuseTexCoord)) * uMaterial.baseColorFactor;
    if (uMaterial.surfaceFactors.w > 0.5 && baseColor.a < uMaterial.surfaceFactors.z) discard;
    gPosition = vec4(v_FragPos, 1.0);

    vec3 normalWS;
    vec3 sampledNormal = texture(uNormalTexture, GetTexCoord(uMaterial.normalTexCoord)).rgb;

    if (length(sampledNormal - vec3(0.5, 0.5, 1.0)) < 0.01)
    {
        normalWS = normalize(v_Normal);
    }
    else
    {
        vec3 normalTS = sampledNormal * 2.0 - 1.0;
        mat3 TBN = mat3(normalize(v_Tangent), normalize(v_Bitangent), normalize(v_Normal));
        normalWS = normalize(TBN * normalTS);
    }
    gNormal = vec4(normalWS, 1.0);
    gAlbedo = baseColor;
    gMetalness = clamp(texture(uMetalnessTexture, GetTexCoord(uMaterial.metalnessTexCoord)).r * uMaterial.surfaceFactors.x, 0.0, 1.0);
    gRoughness = clamp(texture(uRoughnessTexture, GetTexCoord(uMaterial.roughnessTexCoord)).r * uMaterial.surfaceFactors.y, 0.0, 1.0);
    gEntityID = v_EntityID;
    bool valid = v_PreviousValid != 0u && v_PreviousClip.w > 0.0001 && v_CurrentClip.w > 0.0001;
    vec2 velocity = valid ? (v_CurrentClip.xy / v_CurrentClip.w -
                            v_PreviousClip.xy / v_PreviousClip.w) * 0.5 : vec2(0.0);
    gMotion = vec4(velocity, v_PreviousDepth, valid ? 1.0 : 0.0);
}
