uniform sampler2D sceneDepth;
uniform sampler2D normalMap;
uniform mat4 inverseProjection;
const float radius = 25.0;
const float aoMaxDistance = 1500.0;

bool beyondAoRange(vec3 viewPos)
{
    return dot(viewPos,viewPos) > aoMaxDistance * aoMaxDistance;
}

ivec2 sourcePixel(ivec2 halfPixel)
{
    return min(halfPixel*2+1,textureSize(sceneDepth,0)-1);
}

vec3 viewPosition(ivec2 pixel, float depth)
{
    vec2 uv = (vec2(pixel)+0.5)/vec2(textureSize(sceneDepth,0));
    vec4 p = inverseProjection * vec4(uv*2.0-1.0,depth*2.0-1.0,1.0);
    return p.xyz/p.w;
}
