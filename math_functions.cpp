#include "math_functions.h"

#define pi 3.1415926

/* 
Matriz:
​X del eje X | Y del eje X | Z del eje X | Posicion X
X del eje Y | Y del eje Y | Z del eje Y | Posicion Y
X del eje Z | Y del eje Z | Z del eje Z | Posicion Z
    0​      |      0​      |       0​     |      1
*/

float vec3f::length() const
{
    return std::sqrt(x * x + y * y + z * z); // calculamos magnitud
}

float vec3f::sqr_length() const
{
    return (x * x + y * y + z * z);
}

vec3f v3(float x,float y,float z){ 
    return {x,y,z}; 
}

vec3f basic_add(vec3f a, vec3f b){ 
    return {a.x + b.x  ,  a.y + b.y  ,  a.z + b.z}; 
}

vec3f basic_sub(vec3f a, vec3f b){ 
    return {a.x - b.x  ,  a.y - b.y  ,  a.z - b.z};; 
}

vec3f basic_mult(vec3f a, float s){ 
    return {a.x*s,a.y*s,a.z*s}; 
}

float dot_product(vec3f a, vec3f b){ 
    return a.x*b.x + a.y*b.y + a.z*b.z; 
}

vec3f cross_product(vec3f a, vec3f b){ 
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; 
}

vec3f normalizado_vector(vec3f v){
    float l2 = std::max(1e-12f, v.sqr_length());
    float inv = 1.0f / std::sqrt(l2);
    return {v.x*inv, v.y*inv, v.z*inv};
}

mat4 identity_matrix() {
    mat4 r{};

    r.m[0]=1; r.m[5]=1; 
    r.m[10]=1; r.m[15]=1;

    return r;
}

mat4 mult_ma(mat4 a, mat4 b) {
    mat4 r{};
    for (int c=0;c<4;c++){
        for(int rrow=0;rrow<4;rrow++){
            r.m[c*4+rrow] =
                a.m[0*4+rrow]*b.m[c*4+0] +
                a.m[1*4+rrow]*b.m[c*4+1] +
                a.m[2*4+rrow]*b.m[c*4+2] +
                a.m[3*4+rrow]*b.m[c*4+3];
        }
    }
    return r;
}

mat4 translate(vec3f t) {
    mat4 r = identity_matrix();

    r.m[12]=t.x; 
    r.m[13]=t.y; 
    r.m[14]=t.z;

    return r;
}

mat4 scale(float s) {
    mat4 r{};

    r.m[0]=s; 
    r.m[5]=s; 
    r.m[10]=s; 
    r.m[15]=1;

    return r;
}

mat4 rotate_y(float a) {
    mat4 r = identity_matrix();

    float c = std::cos(a);
    float s = std::sin(a);

    r.m[0]= c; 
    r.m[8]= s;
    r.m[2]=-s; 
    r.m[10]=c;

    return r;
}

mat4 perspective(float fovy, float aspect, float zn, float zf) {
    mat4 r{};
    float f = 1.0f / std::tan(fovy * 0.5f);

    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = (zf + zn) / (zn - zf);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * zf * zn) / (zn - zf);

    return r;
}

mat4 look_at(vec3f eye, vec3f at, vec3f up) {
    vec3f f = normalizado_vector(basic_sub(at, eye));
    vec3f s = normalizado_vector(cross_product(f, up));
    vec3f u = cross_product(s, f);

    mat4 r = identity_matrix();
    r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;
    r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;
    r.m[2] =-f.x;  r.m[6] =-f.y;  r.m[10] =-f.z;

    r.m[12] = -dot_product(s, eye);
    r.m[13] = -dot_product(u, eye);
    r.m[14] =  dot_product(f, eye);
    return r;
}

vec3f closest_point_on_triangle(vec3f p, vec3f a, vec3f b, vec3f c)
{
    // from "real-time collision detection" (christer ericson), pinche mamadas, nada mas por eso no salia
    vec3f ab = basic_sub(b,a);
    vec3f ac = basic_sub(c,a);
    vec3f ap = basic_sub(p,a);

    float d1 = dot_product(ab, ap);
    float d2 = dot_product(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return a;

    vec3f bp = basic_sub(p,b);
    float d3 = dot_product(ab, bp);
    float d4 = dot_product(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return b;

    float vc = d1*d4 - d3*d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        float v = d1 / (d1 - d3);
        return basic_add(a, basic_mult(ab, v));
    }

    vec3f cp = basic_sub(p,c);
    float d5 = dot_product(ab, cp);
    float d6 = dot_product(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return c;

    float vb = d5*d2 - d1*d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        float w = d2 / (d2 - d6);
        return basic_add(a, basic_mult(ac, w));
    }

    float va = d3*d6 - d5*d4; // <- esta perra mamada resolvio todo
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        vec3f bc = basic_sub(c,b);
        float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return basic_add(b, basic_mult(bc, w));
    }

    float denom = 1.0f / (va + vb + vc);
    float v = vb * denom;
    float w = vc * denom;
    return basic_add(a, basic_add(basic_mult(ab, v), basic_mult(ac, w)));
}

float normalize_angle(float a)
{
    a = std::fmod(a + pi, 2*pi);
    if (a < 0) a += 2*pi;
    return a - pi;
}

float clampf(float x, float a, float b) {
    return std::max(a, std::min(b, x));
}