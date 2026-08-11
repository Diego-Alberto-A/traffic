#version 330 core

in vec3 vNor;
in vec3 vWorld;

uniform vec3 uLightDir; // direction FROM light (so we do -dot)
uniform vec3 uColor;

out vec4 FragColor;

void main() {
    vec3 n = normalize(vNor);
    float ndl = max(dot(n, normalize(-uLightDir)), 0.0);

    float ambient = 0.20;
    float diff = 0.80 * ndl;

    vec3 col = uColor * (ambient + diff);
    FragColor = vec4(col, 1.0);
}
