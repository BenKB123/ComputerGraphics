#version 330 core
uniform sampler2D source;
uniform bool horizontal;
out vec3 blurred;

void main()
{
    vec2 size = vec2(textureSize(source,0));
    vec2 uv = gl_FragCoord.xy / size;
    vec2 stepUV = (horizontal ? vec2(1,0) : vec2(0,1)) / size;
    // Bilinear filtering combines adjacent taps of a normalized nine-tap Gaussian.
    blurred = 0.227027 * texture(source,uv).rgb;
    blurred += 0.316216 * (texture(source,uv+1.384615*stepUV).rgb
                         + texture(source,uv-1.384615*stepUV).rgb);
    blurred += 0.070270 * (texture(source,uv+3.230769*stepUV).rgb
                         + texture(source,uv-3.230769*stepUV).rgb);
}
