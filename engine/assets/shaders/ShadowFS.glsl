#version 450 core
layout(location = 0) in vec2 v_TexCoord0;
layout(location = 1) in vec2 v_TexCoord1;
layout(location = 2) in vec2 v_TexCoord2;
layout(location = 3) in vec2 v_TexCoord3;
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

void main()
{
    if (uMaterial.surfaceFactors.w > 0.5)
    {
        vec2 uv = v_TexCoord0;
        if (uMaterial.diffuseTexCoord == 1u) uv = v_TexCoord1;
        else if (uMaterial.diffuseTexCoord == 2u) uv = v_TexCoord2;
        else if (uMaterial.diffuseTexCoord == 3u) uv = v_TexCoord3;
        if (texture(uDiffuseTexture, uv).a * uMaterial.baseColorFactor.a < uMaterial.surfaceFactors.z) discard;
    }
}
