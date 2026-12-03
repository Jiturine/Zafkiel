#version 450 core

layout(location = 0) out vec4 FragColor;

layout(location = 0) in vec2 v_TexCoord;

struct DirLight
{
    vec3 color;
    float intensity;
    vec3 direction;
};

static uniform GlobalUBO {
    vec3 viewPos;
    mat4 viewMatrix;
    mat4 projectionMatrix;
    mat4 viewProjectionMatrix;
    mat4 previousViewProjectionMatrix;
    mat4 previousViewMatrix;
} uGlobal;

uniform sampler2D uPosition;

uniform sampler2D uNormal;

uniform sampler2D uAlbedo;

uniform sampler2D uMetalness;

uniform sampler2D uRoughness;

uniform sampler2D uShadowMap;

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

float CalcShadow(vec3 fragPos, vec3 normal, vec3 lightDir)
{
    // 世界空间的法线偏移随阴影图分辨率缩放，而不是随相机空间 Z 值变化。
    float normalOffset = uShadow.shadowWorldTexel * 0.5 * (1.0 - max(dot(normal, lightDir), 0.0));
    vec4 lightSpacePos = uShadow.lightViewProjection * vec4(fragPos + normal * normalOffset, 1.0);
    vec3 lightNdc = lightSpacePos.xyz / lightSpacePos.w;
    vec2 shadowUV = lightNdc.xy * 0.5 + 0.5;
    float currentDepth = (lightNdc.z - uShadow.shadowNdcMinZ) / (1.0 - uShadow.shadowNdcMinZ);
    vec2 uvDx = dFdx(shadowUV), uvDy = dFdy(shadowUV);
    float depthDx = dFdx(currentDepth), depthDy = dFdy(currentDepth);
    float determinant = uvDx.x * uvDy.y - uvDx.y * uvDy.x;
    vec2 depthGradient = abs(determinant) > 1e-8
        ? vec2(depthDx * uvDy.y - depthDy * uvDx.y, uvDx.x * depthDy - uvDy.x * depthDx) / determinant
        : vec2(0.0);
    if (any(lessThan(shadowUV, vec2(0.0))) || any(greaterThan(shadowUV, vec2(1.0))) ||
        currentDepth < 0.0 || currentDepth > 1.0)
        return 0.0;

    float bias = uShadow.shadowWorldTexel * 0.25 / uShadow.shadowDepthRange;
    vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0));
    float shadow = 0.0;
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            vec2 offset = vec2(x, y) * texelSize;
            float closestDepth = texture(uShadowMap, shadowUV + offset).r;
            // 在每个 PCF 采样点使用阴影接收平面的对应深度进行比较，
            // 而不是在斜面上始终使用中心深度，否则容易产生自阴影条纹。
            float receiverDepth = currentDepth + dot(depthGradient, offset);
            shadow += receiverDepth - bias > closestDepth ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

vec3 FresnelSchlick(float cosTheta, vec3 F0)
{
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}  

float DistributionGGX(vec3 N, vec3 H, float roughness)
{
    float a      = roughness*roughness;
    float a2     = a*a;
    float NdotH  = max(dot(N, H), 0.0);
    float NdotH2 = NdotH*NdotH;

    float num   = a2;
    float denom = (NdotH2 * (a2 - 1.0) + 1.0);
    const float PI = 3.14159265359;
    denom = PI * denom * denom;

    return num / denom;
}

float GeometrySchlickGGX(float NdotV, float roughness)
{
    float r = (roughness + 1.0);
    float k = (r*r) / 8.0;

    float num   = NdotV;
    float denom = NdotV * (1.0 - k) + k;

    return num / denom;
}
float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness)
{
    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);
    float ggx2  = GeometrySchlickGGX(NdotV, roughness);
    float ggx1  = GeometrySchlickGGX(NdotL, roughness);

    return ggx1 * ggx2;
}

vec3 CalcDirLight(DirLight light, vec3 fragPos, vec3 normal, vec3 viewDir, vec3 albedo, float metalness, float roughness)
{
    vec3 lightDir = normalize(-light.direction);
    vec3 halfDir = normalize(lightDir + viewDir);

    vec3 F0 = vec3(0.04); 
    F0 = mix(F0, albedo, metalness);
    vec3 F = FresnelSchlick(max(dot(halfDir, viewDir), 0.0), F0);

    float NDF = DistributionGGX(normal, halfDir, roughness);       
    float G = GeometrySmith(normal, viewDir, lightDir, roughness);       
    vec3 f_specular = NDF * G * F / (4.0 * max(dot(normal, viewDir), 0.0) * max(dot(normal, lightDir), 0.0) + 0.001);

    const float PI = 3.14159265359;
    float NdotL = max(dot(normal, lightDir), 0.0);
    vec3 f_diffuse = (1.0 - metalness) * (vec3(1.0) - F) * albedo / PI;

    vec3 result = (f_diffuse + f_specular) * light.color * light.intensity * NdotL;
    return result;
}

void main()
{
    vec3 FragPos = texture(uPosition, v_TexCoord).rgb;
    vec3 Normal = texture(uNormal, v_TexCoord).rgb;
    if (dot(Normal, Normal) < 0.1) { FragColor = vec4(0, 0, 0, 1); return; }
    vec3 Albedo = texture(uAlbedo, v_TexCoord).rgb;
    Normal = normalize(Normal);
    float metalness = clamp(texture(uMetalness, v_TexCoord).r, 0.0, 1.0);
    float roughness = clamp(texture(uRoughness, v_TexCoord).r, 0.045, 1.0);
    DirLight light;
    light.color = uShadow.lightColor;
    light.intensity = uShadow.lightIntensity;
    light.direction = uShadow.lightDirection;

    vec3 viewDir = normalize(uGlobal.viewPos - FragPos);
    vec3 lightDir = normalize(-light.direction);
    float shadow = CalcShadow(FragPos, normalize(Normal), lightDir);

    vec3 direct = CalcDirLight(light, FragPos, Normal, viewDir, Albedo, metalness, roughness);
    FragColor = vec4(direct * (1.0 - shadow), 1.0);
}
