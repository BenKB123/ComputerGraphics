#version 330 core
#include "shaders/environment.glsl"
in vec3 skyDirection;
out vec3 finalColor;

void main()
{
    finalColor = sampleEnvironment(skyDirection);
}
