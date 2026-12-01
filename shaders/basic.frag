#version 330 core
in vec3 vNor;
in vec2 vUV;
uniform vec3 uLightDir;
uniform sampler2D uTexture;
uniform vec4 uBaseColor;
uniform float uAlphaCutoff;
out vec4 FragColor;
void main() {
    vec4 texColor = texture(uTexture, vUV) * uBaseColor;
    if (uAlphaCutoff >= 0.0 && texColor.a < uAlphaCutoff) discard;
    float ndl = max(dot(normalize(vNor), normalize(-uLightDir)), 0.0);
    FragColor = vec4(texColor.rgb * (0.2 + 0.8 * ndl), texColor.a);
}
