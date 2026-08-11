#version 330 core

layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNor;
layout(location=2) in vec2 aUV;

uniform mat4 uMVP;
uniform mat4 uModel;

out vec3 vNor;
out vec3 vWorld;
out vec2 vUV;

void main(){
    vec4 w = uModel * vec4(aPos,1.0);
    vWorld = w.xyz;

    vNor = normalize(mat3(uModel)*aNor);
    vUV = aUV;

    gl_Position = uMVP * vec4(aPos,1.0);
}