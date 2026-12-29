#version 330 core
#include "shaders/terrain/surface.glsl"
#include "shaders/raytracing/reflections.glsl"
#include "shaders/raytracing/soft_shadows.glsl"

vec3 softTerrainLighting(vec3 albedo, vec3 normal)
{
    float diffuse = max(dot(normal,-lightDirection),0.0);
    float skier = calculateShadow(skierShadowMap,lightSpacePosition,diffuse);
    if (diffuse <= 0.0 || skier >= 1.0) return litColor(albedo,diffuse,1.0);
    float scenery = sceneryShadow(worldPosition,normal);
    return litColor(albedo,diffuse,1.0 - (1.0-skier)*(1.0-scenery));
}

void main()
{
    float snow = snowCoverage();
    vec3 albedo = terrainAlbedo(snow);
    vec3 normal = normalize(worldNormal);
    vec3 surface = softTerrainLighting(albedo,normal);
    sceneEmission = snowBloom(surface,snow);
    sceneNormal = normal;
    sceneAmbient = ambientLight(albedo);
    finalColor = surface;
    if (snow < 1.0) {
        vec3 view = normalize(cameraPosition - worldPosition);
        float weight = (1.0-snow) * iceFresnel(dot(normal,view));
        vec3 reflectedEmission;
        vec3 reflection = lakeReflection(worldPosition,normal,reflectedEmission);
        sceneEmission = mix(sceneEmission,reflectedEmission,weight);
        finalColor = mix(surface,reflection,weight);
        sceneAmbient *= 1.0-weight;
    }
}
