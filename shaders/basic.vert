#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNor;
layout(location=2) in vec2 aUV;
layout(location=3) in vec4 aJoints;
layout(location=4) in vec4 aWeights;

uniform mat4 uModel;          // Mesh-local -> world, including the instance's T * R * S.
uniform mat4 uViewProjection; // World -> clip space, shared by every object in the frame.
uniform bool uSkinned;
uniform samplerBuffer uJointMatrices;
out vec3 vNor;
out vec2 vUV;

mat4 jointMatrix(int joint) {
    int first = joint * 4;
    return mat4(texelFetch(uJointMatrices, first),
                texelFetch(uJointMatrices, first + 1),
                texelFetch(uJointMatrices, first + 2),
                texelFetch(uJointMatrices, first + 3));
}
void main() {
    mat4 skin = mat4(1.0);
    if (uSkinned) {
        skin = aWeights.x * jointMatrix(int(aJoints.x))
             + aWeights.y * jointMatrix(int(aJoints.y))
             + aWeights.z * jointMatrix(int(aJoints.z))
             + aWeights.w * jointMatrix(int(aJoints.w));
    }
    mat4 meshToWorld = uModel * skin;
    vec4 worldPosition = meshToWorld * vec4(aPos, 1.0);
    mat3 linearTransform = mat3(meshToWorld);
    // Inverse transpose handles nonuniform scales. The fallback also permits zero-scale animation keys.
    vNor = abs(determinant(linearTransform)) > 1e-8
         ? transpose(inverse(linearTransform)) * aNor
         : linearTransform * aNor;
    vUV = aUV;
    gl_Position = uViewProjection * worldPosition;
}
