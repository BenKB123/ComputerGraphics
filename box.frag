#version 330 core

in vec3 color;
in vec3 worldPosition;
in vec3 worldNormal; 
in vec4 lightSpacePosition;

out vec3 finalColor;

uniform vec3 lightPosition;
uniform vec3 lightIntensity;
uniform sampler2D shadowMap;
const float pi = 3.1415;
const float exposureValue = 0.02;


float calculateShadow(vec4 lightPosition)
{
    if (lightPosition.w <= 0.0){
        return 0.0;
	}

    vec3 ndc = lightPosition.xyz / lightPosition.w;

    // Ignore points outside frustum
    if (any(lessThan(ndc, vec3(-1.0))) ||
        any(greaterThan(ndc, vec3(1.0))))
        return 0.0;

    vec3 texCoords = ndc * 0.5 + 0.5;
    float closestDepth = texture(shadowMap, texCoords.xy).r;
    float currentDepth = texCoords.z;
    float bias = 0.002;

    return currentDepth - bias > closestDepth ? 1.0 : 0.0;
}

void main()
{
	vec3 lightDirection = lightPosition - worldPosition;
	vec3 BRDF = color/pi;
	float cosTheta = max(
		dot(normalize(lightDirection), normalize(worldNormal)), 0.0);
	vec3 lightSourceIrradiance = cosTheta*(lightIntensity/(4*pi*(dot(lightDirection, lightDirection))));
	float shadow = calculateShadow(lightSpacePosition);
	vec3 LambertianIllumination = (1.0 - shadow)*(BRDF * lightSourceIrradiance) + (color * exposureValue);
	vec3 toneMappedVersion = LambertianIllumination / (1 + LambertianIllumination);
	finalColor = pow(toneMappedVersion, vec3(1/2.2));
	

}
