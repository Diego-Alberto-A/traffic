#include "math_functions.h"
#include <stdexcept>

#define pi 3.1415926



float vec3f::length() const
{
    return std::sqrt(x * x + y * y + z * z);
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
    return {a.x - b.x  ,  a.y - b.y  ,  a.z - b.z};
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
    // Closest-point regions from Real-Time Collision Detection (Christer Ericson).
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

    float va = d3*d6 - d5*d4;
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

mat4 scale(vec3f s) {
    mat4 result = identity_matrix();
    result.m[0] = s.x;
    result.m[5] = s.y;
    result.m[10] = s.z;
    return result;
}

mat4 rotate_quaternion(const float* q) {
    float norm = std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3]);
    if (norm < 1e-12f) throw std::runtime_error("Zero-length rotation quaternion");
    float x=q[0]/norm, y=q[1]/norm, z=q[2]/norm, w=q[3]/norm;
    mat4 r = identity_matrix();
    r.m[0]=1-2*(y*y+z*z); r.m[4]=2*(x*y-z*w); r.m[8]=2*(x*z+y*w);
    r.m[1]=2*(x*y+z*w); r.m[5]=1-2*(x*x+z*z); r.m[9]=2*(y*z-x*w);
    r.m[2]=2*(x*z-y*w); r.m[6]=2*(y*z+x*w); r.m[10]=1-2*(x*x+y*y);
    return r;
}

vec3f transform_point(const mat4& m, vec3f p) {
    return {m.m[0]*p.x+m.m[4]*p.y+m.m[8]*p.z+m.m[12],
            m.m[1]*p.x+m.m[5]*p.y+m.m[9]*p.z+m.m[13],
            m.m[2]*p.x+m.m[6]*p.y+m.m[10]*p.z+m.m[14]};
}

mat4 inverse_matrix(const mat4& matrix) {
    double a[4][8]{};
    for (int row=0; row<4; ++row) {
        for (int col=0; col<4; ++col) a[row][col]=matrix.m[col*4+row];
        a[row][row+4]=1;
    }
    for (int col=0; col<4; ++col) {
        int pivot=col;
        for (int row=col+1; row<4; ++row)
            if (std::abs(a[row][col])>std::abs(a[pivot][col])) pivot=row;
        if (std::abs(a[pivot][col])<1e-15) throw std::runtime_error("Singular transform matrix");
        for (int k=0; k<8; ++k) std::swap(a[col][k],a[pivot][k]);
        double divisor=a[col][col];
        for (int k=0; k<8; ++k) a[col][k]/=divisor;
        for (int row=0; row<4; ++row) if (row!=col) {
            double factor=a[row][col];
            for (int k=0; k<8; ++k) a[row][k]-=factor*a[col][k];
        }
    }
    mat4 result{};
    for (int row=0; row<4; ++row)
        for (int col=0; col<4; ++col) result.m[col*4+row]=float(a[row][col+4]);
    return result;
}
