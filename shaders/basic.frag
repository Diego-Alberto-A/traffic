#version 330 core

in vec3 vNor;
in vec3 vWorld;
in vec2 vUV;

uniform vec3 uLightDir;
uniform sampler2D uTexture;

out vec4 FragColor;

void main()
{
    vec3 n = normalize(vNor);

    float ndl = max(dot(n, normalize(-uLightDir)), 0.0);

    float ambient = 0.2;
    float diff = 0.8 * ndl;

    vec4 texColor = texture(uTexture, vUV);

    vec3 col = texColor.rgb * (ambient + diff);

    FragColor = vec4(col, texColor.a);
}