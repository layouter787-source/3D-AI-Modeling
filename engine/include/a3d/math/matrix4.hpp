#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include "a3d/math/quaternion.hpp"

namespace a3d {
// Column-major matrix. Its memory layout is suitable for common GPU APIs.
struct Mat4 {
    std::array<float,16> values{};
    static Mat4 identity() {
        Mat4 r{}; r.values[0]=r.values[5]=r.values[10]=r.values[15]=1.0F; return r;
    }
    static Mat4 translation(const Vec3& p) {
        Mat4 r=identity(); r.values[12]=p.x; r.values[13]=p.y; r.values[14]=p.z; return r;
    }
    static Mat4 scale(const Vec3& s) {
        Mat4 r=identity(); r.values[0]=s.x; r.values[5]=s.y; r.values[10]=s.z; return r;
    }
    static Mat4 rotation(const Quaternion& source) {
        const Quaternion q=source.normalized();
        const float xx=q.x*q.x, yy=q.y*q.y, zz=q.z*q.z;
        const float xy=q.x*q.y, xz=q.x*q.z, yz=q.y*q.z;
        const float wx=q.w*q.x, wy=q.w*q.y, wz=q.w*q.z;
        Mat4 r=identity();
        r.values[0]=1-2*(yy+zz); r.values[1]=2*(xy+wz); r.values[2]=2*(xz-wy);
        r.values[4]=2*(xy-wz); r.values[5]=1-2*(xx+zz); r.values[6]=2*(yz+wx);
        r.values[8]=2*(xz+wy); r.values[9]=2*(yz-wx); r.values[10]=1-2*(xx+yy);
        return r;
    }
    Mat4 operator*(const Mat4& b) const {
        Mat4 r{};
        for(std::size_t c=0;c<4;++c) for(std::size_t row=0;row<4;++row) {
            float sum=0.0F;
            for(std::size_t k=0;k<4;++k) sum+=values[k*4+row]*b.values[c*4+k];
            r.values[c*4+row]=sum;
        }
        return r;
    }
    Vec3 transform_point(const Vec3& p) const {
        const float x=values[0]*p.x+values[4]*p.y+values[8]*p.z+values[12];
        const float y=values[1]*p.x+values[5]*p.y+values[9]*p.z+values[13];
        const float z=values[2]*p.x+values[6]*p.y+values[10]*p.z+values[14];
        const float w=values[3]*p.x+values[7]*p.y+values[11]*p.z+values[15];
        return std::fabs(w)>1.0e-7F && std::fabs(w-1.0F)>1.0e-7F
            ? Vec3{x/w,y/w,z/w} : Vec3{x,y,z};
    }
};
} // namespace a3d
