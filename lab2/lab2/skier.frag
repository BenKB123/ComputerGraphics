#version 330 core

// Shared by the skier and snow.
in vec4 lightSpacePosition;
in vec3 worldNormal;
in vec2 uv;
out vec3 finalColor;

uniform vec3 lightDirection;
uniform sampler2D shadowMap;
uniform sampler2D textureSampler;
uniform bool useTexture;
uniform vec3 solidColor = vec3(1.0);

float calculateShadow(vec4 position, float cosTheta)
{
    vec3 coords = position.xyz / position.w * 0.5 + 0.5;
    if (any(lessThan(coords, vec3(0))) || any(greaterThan(coords, vec3(1))))
        return 0.0;

    // Average nine depth comparisons and increase bias on grazing surfaces.
    float bias = max(0.00025, 0.0015 * (1.0 - cosTheta));
    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y) {
            float depth = texture(shadowMap, coords.xy + vec2(x,y) * texel).r;
            shadow += coords.z - bias > depth ? 1.0 : 0.0;
        }
    return shadow / 9.0;
}

void main()
{
    vec3 baseColor = useTexture ? texture(textureSampler, uv).rgb : solidColor;
    float diffuse = max(dot(normalize(worldNormal), -lightDirection), 0.0);
    float shadow = calculateShadow(lightSpacePosition, diffuse);
    vec3 sunlight = vec3(3.2, 3.0, 2.7);
    vec3 ambient = vec3(0.30, 0.40, 0.58);
    vec3 v = baseColor * (ambient + (1.0 - shadow) * sunlight * diffuse);
    v = v / (1.0 + v);
    finalColor = pow(v, vec3(1.0 / 2.2));
}
