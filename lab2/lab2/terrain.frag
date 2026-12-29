#version 330 core
#include "shaders/terrain/surface.glsl"

void main()
{
    float snow = snowCoverage();
    vec3 albedo = terrainAlbedo(snow);
    sceneNormal = normalize(worldNormal);
    sceneAmbient = ambientLight(albedo);
    finalColor = directLighting(albedo, worldNormal, lightSpacePosition);
}
