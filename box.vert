#version 330 core

// Input
layout(location = 0) in vec3 vertexPosition;
layout(location = 1) in vec3 vertexColor;
layout(location = 2) in vec3 vertexNormal;

// Output
out vec3 color;
out vec3 worldPosition;
out vec3 worldNormal;
out vec4 lightSpacePosition;

uniform mat4 MVP;
uniform mat4 model;
uniform mat4 lightSpaceMatrix;

void main() {

    vec4 localPosition = vec4(vertexPosition, 1);
    // Transform vertex
    gl_Position =  MVP * localPosition;
    
    color = vertexColor;

    // World-space geometry 
    vec4 worldPositionBefore = model*localPosition;
    worldPosition = worldPositionBefore.xyz;
    worldNormal = normalize(mat3(transpose(inverse(model))) * vertexNormal);

    lightSpacePosition = lightSpaceMatrix * worldPositionBefore;
}
