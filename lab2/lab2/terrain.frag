#version 330 core
#include "shaders/terrain/surface.glsl"

void main()
{
    finalColor = directLighting(terrainAlbedo(snowCoverage()), worldNormal, lightSpacePosition);
}
