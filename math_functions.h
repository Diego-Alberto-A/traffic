#pragma once

#include <cmath>
#include <algorithm>

struct vec2 { 
    float x,y; 
};

struct vec3f
{
    float x, y, z;

    float length() const;
    float sqr_length() const;
};

struct mat4
{
    float m[16]; // column-major layout
};

// initializators

vec3f v3(
    float x, float y, float z
);

// basic vector operations
vec3f basic_add(vec3f a, vec3f b);
vec3f basic_sub(vec3f a, vec3f b);
vec3f basic_mult(vec3f a, float s);

float dot_product(vec3f a, vec3f b);
vec3f cross_product(vec3f a, vec3f b);
vec3f normalizado_vector(vec3f v);

vec3f closest_point_on_triangle(vec3f p, vec3f a, vec3f b, vec3f c);

// Matrix creation
mat4 identity_matrix();
mat4 translate(vec3f t);
mat4 scale(vec3f s);
mat4 rotate_quaternion(const float* xyzw);
mat4 inverse_matrix(const mat4& matrix);
vec3f transform_point(const mat4& matrix, vec3f point);
mat4 rotate_y(float a);
mat4 perspective(float fovy, float aspect, float zn, float zf);
mat4 look_at(vec3f eye, vec3f at, vec3f up);



// Matrix operations
mat4 mult_ma(mat4 a, mat4 b);

float normalize_angle(float a);
// Object-space -> world-space. With column vectors, scale happens first.
struct transform {
    vec3f position = {0, 0, 0};
    float yaw = 0.0f;
    vec3f scaling = {1, 1, 1};
    mat4 model_matrix = identity_matrix();

    void update_model_matrix() {
        const mat4 translation_matrix = translate(position);
        const mat4 rotation_matrix = rotate_y(yaw);
        const mat4 scale_matrix = scale(scaling);
        model_matrix = mult_ma(translation_matrix,
                              mult_ma(rotation_matrix, scale_matrix));
    }
};
