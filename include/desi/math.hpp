#pragma once
#include <algorithm>
#include <cmath>

namespace desi {
constexpr float pi = 3.14159265358979323846f;
struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3 operator+(Vec3 b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec3 operator-(Vec3 b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec3 operator*(float k) const { return {x*k,y*k,z*k}; }
};
inline float dot(Vec3 a, Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
inline Vec3 normalized(Vec3 a) {
    float n = std::sqrt(dot(a,a));
    return n > 0.00001f ? a*(1.0f/n) : Vec3{};
}
struct Mat4 {
    float m[16]{};
    static Mat4 identity() {
        Mat4 a; a.m[0]=a.m[5]=a.m[10]=a.m[15]=1; return a;
    }
};
inline Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 c;
    for(int col=0;col<4;++col) for(int row=0;row<4;++row)
        for(int k=0;k<4;++k) c.m[col*4+row]+=a.m[k*4+row]*b.m[col*4+k];
    return c;
}
inline Mat4 transform(Vec3 p, Vec3 s, float yaw=0) {
    Mat4 a=Mat4::identity(); float c=std::cos(yaw), t=std::sin(yaw);
    a.m[0]=c*s.x; a.m[2]=-t*s.x; a.m[5]=s.y;
    a.m[8]=t*s.z; a.m[10]=c*s.z;
    a.m[12]=p.x; a.m[13]=p.y; a.m[14]=p.z; return a;
}
inline Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up={0,1,0}) {
    Vec3 f=normalized(target-eye), s=normalized(cross(f,up)), u=cross(s,f);
    Mat4 a=Mat4::identity();
    a.m[0]=s.x; a.m[4]=s.y; a.m[8]=s.z;
    a.m[1]=u.x; a.m[5]=u.y; a.m[9]=u.z;
    a.m[2]=-f.x; a.m[6]=-f.y; a.m[10]=-f.z;
    a.m[12]=-dot(s,eye); a.m[13]=-dot(u,eye); a.m[14]=dot(f,eye);
    return a;
}
inline Mat4 perspective(float fov,float aspect,float nearZ,float farZ) {
    Mat4 a; float f=1/std::tan(fov*0.5f);
    a.m[0]=f/aspect; a.m[5]=f; a.m[10]=(farZ+nearZ)/(nearZ-farZ);
    a.m[11]=-1; a.m[14]=(2*farZ*nearZ)/(nearZ-farZ); return a;
}
inline Mat4 ortho(float l,float r,float b,float t,float n,float f) {
    Mat4 a=Mat4::identity(); a.m[0]=2/(r-l); a.m[5]=2/(t-b); a.m[10]=-2/(f-n);
    a.m[12]=-(r+l)/(r-l); a.m[13]=-(t+b)/(t-b); a.m[14]=-(f+n)/(f-n); return a;
}
struct Plane { Vec3 n; float d; };
struct Frustum {
    Plane planes[6];
    explicit Frustum(const Mat4& a) {
        for(int i=0;i<6;++i) {
            int axis=i/2; float sign=(i%2==0)?1.0f:-1.0f;
            Vec3 n={a.m[3]+sign*a.m[axis],a.m[7]+sign*a.m[4+axis],a.m[11]+sign*a.m[8+axis]};
            float d=a.m[15]+sign*a.m[12+axis], len=std::sqrt(dot(n,n));
            planes[i]={n*(1/len),d/len};
        }
    }
    bool sphere(Vec3 p,float radius) const {
        for(const auto& plane:planes) if(dot(plane.n,p)+plane.d < -radius) return false;
        return true;
    }
};
}
