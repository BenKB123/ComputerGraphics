#version 330 core
uniform sampler2D source;
out vec3 bright;

void main()
{
    // Threshold emission alone, allowing dim Fresnel reflections to contribute.
    ivec2 size = textureSize(source,0);
    ivec2 base = 2*ivec2(gl_FragCoord.xy);
    bright = vec3(0);
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x) {
            vec3 e = texelFetch(source,min(base+ivec2(x,y),size-1),0).rgb;
            float luminance = dot(e,vec3(0.2126,0.7152,0.0722));
            bright += 0.25 * e * smoothstep(0.02,0.20,luminance);
        }
}
