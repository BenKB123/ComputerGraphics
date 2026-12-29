uniform samplerCube environmentMap;

vec3 sampleEnvironment(vec3 direction)
{
    // Match the display-encoded atlas and the final gamma pass.
    return pow(textureLod(environmentMap, direction, 0.0).rgb, vec3(2.2));
}
