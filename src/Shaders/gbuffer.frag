#version 460 core

// G-Buffer outputs
layout (location = 0) out vec4 gAlbedoAO;      // RGB: Albedo, A: Ambient Occlusion
layout (location = 1) out vec4 gNormalMetallic; // RGB: World space normal, A: Metallic
layout (location = 2) out vec4 gRoughEmissive;  // R: Roughness, GBA: Emissive
layout (location = 3) out vec4 gVelocityReflective; // RG: UV velocity, B: Reflective, A: Unused

// Inputs from vertex shader
layout (location = 0) in vec2 TexCoord;
layout (location = 1) in vec3 FragPos;
layout (location = 2) in mat3 TBN; //TBN uses 2,3,4
layout (location = 5) noperspective in vec2 CurrentNDC;
layout (location = 6) noperspective in vec2 PrevNDC;

// Samplers stay out of the material struct. Mixing them with flags makes some
// drivers swap texture units between launches, which shows a normal map as albedo.
layout(location = 0, binding = 0) uniform sampler2D albedoMap;
layout(location = 1, binding = 1) uniform sampler2D normalMap;
layout(location = 2, binding = 2) uniform sampler2D metallicMap;
layout(location = 3, binding = 3) uniform sampler2D roughnessMap;
layout(location = 4, binding = 4) uniform sampler2D AOMap;
layout(location = 5, binding = 5) uniform sampler2D emissiveMap;
layout(location = 6, binding = 6) uniform sampler2D metalRoughMap;
layout(location = 7, binding = 7) uniform sampler2D opacityMap;

struct Material {
    vec4  albedo;
    float metallic;
    float roughness;
    float opacity;
    vec3  emissiveColor;
    float emissiveIntensity;
    float reflectivity;
    float alphaCutoff;
    int hasAlbedoMap;
    int hasNormalMap;
    int hasMetallicMap;
    int hasRoughnessMap;
    int hasMetalRoughMap;
    int hasAOMap;
    int hasEmissiveMap;
    int hasOpacityMap;
    int alphaMask;
    int twoSided;
};

uniform Material material;

vec3 getNormalFromMap()
{
    if(material.hasNormalMap != 0) {
        // Sample normal from texture

        vec3 tangentNormal = texture(normalMap, TexCoord).rgb;
        tangentNormal = tangentNormal * 2.0f - 1.0f;

        vec3 worldNormal = TBN * tangentNormal;
        
        // Only normalize once at the end
        return normalize(worldNormal);
    }
    
    return normalize(TBN[2]);
}

void main()
{
    //discard;
    // Early discard for transparent pixels
    float alpha = material.opacity;
    if (material.hasAlbedoMap != 0)
        alpha *= texture(albedoMap, TexCoord).a;
    else
        alpha *= material.albedo.a;
    if (material.hasOpacityMap != 0)
        alpha *= texture(opacityMap, TexCoord).r;
    
    // Opaque materials ignore alpha. Masked foliage discards below its cutoff
    // so the card's padding is not blended in as a tinted blob.
    if (material.alphaMask != 0 && alpha < material.alphaCutoff)
        discard;

    // 1. Albedo and AO
    vec3 albedo = material.hasAlbedoMap != 0 ? texture(albedoMap, TexCoord).rgb : material.albedo.rgb;
    float ao = material.hasAOMap != 0 ? texture(AOMap, TexCoord).r : 1.0;
    gAlbedoAO = vec4(albedo, ao);

    // 2. Normal and Metallic
    vec3 normal = getNormalFromMap();
    if (material.twoSided != 0 && !gl_FrontFacing)
        normal = -normal;
    float metallic = material.metallic;
    if (material.hasMetalRoughMap != 0) {
        metallic = texture(metalRoughMap, TexCoord).b;
    }
    else if (material.hasMetallicMap != 0) {
        metallic = texture(metallicMap, TexCoord).r;
    }
    gNormalMetallic = vec4(normal * 0.5 + 0.5, metallic);

    // 3. Roughness and Emissive
    float roughness = material.roughness;
    if (material.hasMetalRoughMap != 0) {
        roughness = texture(metalRoughMap, TexCoord).g;
    }
    else if (material.hasRoughnessMap != 0) {
        roughness = texture(roughnessMap, TexCoord).r;
    }
    roughness = clamp(roughness, 0.05, 1.0);

    vec3 emissive = material.emissiveColor * material.emissiveIntensity;
    if (material.hasEmissiveMap != 0) {
        emissive *= texture(emissiveMap, TexCoord).rgb;
    }

    gRoughEmissive = vec4(roughness, emissive);

    // UV delta so TAA can subtract this from TexCoords directly.
    vec2 velocity = (CurrentNDC - PrevNDC) * 0.5;

    // Calculate reflectivity based on Fresnel equation approximation
    float F0 = material.reflectivity; // Base reflectivity at normal incidence
    float dielectricReflectivity = F0;
    float metallicReflectivity = 1.0; // Metals reflect almost all light
    float reflectivity = mix(dielectricReflectivity, metallicReflectivity, metallic);

    // Modify reflectivity based on roughness (rougher surfaces reflect less clearly)
    reflectivity *= max(0.2, 1.0 - roughness * 0.7);

    // Ensure reflectivity stays in reasonable range
    reflectivity = clamp(reflectivity, 0.0, 1.0);

    gVelocityReflective = vec4(velocity, reflectivity, 0);
}
