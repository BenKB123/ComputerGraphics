#version 330 core

layout(location = 0) in vec3 vertexPosition;
layout(location = 1) in vec3 vertexNormal;
layout(location = 2) in vec2 vertexUV;
layout(location = 3) in vec4 joints;
layout(location = 4) in vec4 weights;

out vec4 lightSpacePosition;
out vec3 worldNormal;
out vec2 uv;

uniform mat4 VP;
uniform mat4 model;
uniform mat4 lightSpaceMatrix;
uniform mat4 jointMatrices[50];

void main()
{
    // Linear blend skinning
    mat4 skinMatrix =
        weights.x * jointMatrices[int(joints.x)] +
        weights.y * jointMatrices[int(joints.y)] +
        weights.z * jointMatrices[int(joints.z)] +
        weights.w * jointMatrices[int(joints.w)];

    // Apply skeletal transformation
    mat4 world = model * skinMatrix;
    vec4 position = world * vec4(vertexPosition, 1.0);

    // Transform surface normal
    worldNormal = normalize(
        transpose(inverse(mat3(world))) * vertexNormal
    );

    lightSpacePosition = lightSpaceMatrix * position;

    // Pass texture coordinates
    uv = vertexUV;

    // Apply camera transformation
    gl_Position = VP * position;
}