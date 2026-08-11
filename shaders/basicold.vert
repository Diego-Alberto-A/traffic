#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNor;

uniform mat4 uMVP;
uniform mat4 uModel;

out vec3 vNor;
out vec3 vWorld;

void main() {
    vec4 w = uModel * vec4(aPos, 1.0);
    vWorld = w.xyz;

    vec3 n = mat3(uModel) * aNor;
    vNor = normalize(n);

    gl_Position = uMVP * vec4(aPos, 1.0);
}
