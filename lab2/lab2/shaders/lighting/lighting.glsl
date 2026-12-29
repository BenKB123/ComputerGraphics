uniform vec3 lightDirection;
uniform sampler2D shadowMap;

float calculateShadow(sampler2D depthMap, vec4 position, float cosTheta)
{
    vec3 coords = position.xyz / position.w * 0.5 + 0.5;
    if (any(lessThan(coords, vec3(0))) || any(greaterThan(coords, vec3(1))))
        return 0.0;

    float bias = max(0.00025, 0.0015 * (1.0 - cosTheta));
    vec2 texel = 1.0 / vec2(textureSize(depthMap, 0));
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y) {
            float depth = textureLod(depthMap, coords.xy + vec2(x,y) * texel, 0.0).r;
            shadow += coords.z - bias > depth ? 1.0 : 0.0;
        }
    return shadow / 9.0;
}

vec3 ambientLight(vec3 albedo)
{
    return albedo * vec3(0.30, 0.40, 0.58);
}

vec3 litColor(vec3 baseColor, float diffuse, float shadow)
{
    vec3 sunlight = vec3(3.2, 3.0, 2.7);
    return ambientLight(baseColor) + baseColor * (1.0 - shadow) * sunlight * diffuse;
}

vec3 directLighting(vec3 baseColor, vec3 worldNormal, vec4 lightSpacePosition)
{
    float diffuse = max(dot(normalize(worldNormal), -lightDirection), 0.0);
    return litColor(baseColor, diffuse, calculateShadow(shadowMap, lightSpacePosition, diffuse));
}
