#version 330 core
#include "shaders/environment.glsl"
in vec3 skyDirection;
#include "shaders/scene_outputs.glsl"

void main()
{
    sceneEmission = vec3(0);
    sceneNormal = vec3(0);
    sceneAmbient = vec3(0);
    finalColor = sampleEnvironment(skyDirection);
}
