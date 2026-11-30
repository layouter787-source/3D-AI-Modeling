#include "a3d/geometry/mesh.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
namespace a3d {
namespace {
constexpr float kPi=3.14159265358979323846F;
void add_vertex(MeshData& m,const Vec3& p,const Vec3& n,const Vec2& uv) {
    m.vertices.push_back(MeshVertex{p,n,uv});
}
void add_quad(MeshData& m,const Vec3& a,const Vec3& b,const Vec3& c,const Vec3& d,const Vec3& n) {
    const std::uint32_t base=static_cast<std::uint32_t>(m.vertices.size());
    add_vertex(m,a,n,{0,0}); add_vertex(m,b,n,{1,0});
    add_vertex(m,c,n,{1,1}); add_vertex(m,d,n,{0,1});
    m.indices.insert(m.indices.end(),{base,base+1,base+2,base,base+2,base+3});
}
Result<void> validate_options(const PrimitiveOptions& o) {
    if(!std::isfinite(o.size)||o.size<=0)
        return Result<void>::failure(ErrorCode::InvalidArgument,"Primitive size must be finite and positive");
    if(o.radial_segments<3||o.radial_segments>512)
        return Result<void>::failure(ErrorCode::InvalidArgument,"Radial segments must be between 3 and 512");
    if(o.height_segments<1||o.height_segments>256)
        return Result<void>::failure(ErrorCode::InvalidArgument,"Height segments must be between 1 and 256");
    if(o.ring_segments<2||o.ring_segments>256)
        return Result<void>::failure(ErrorCode::InvalidArgument,"Sphere rings must be between 2 and 256");
    return Result<void>::success();
}
MeshData make_cube(float size) {
    MeshData m; const float h=size*0.5F;
    add_quad(m,{-h,-h,h},{h,-h,h},{h,h,h},{-h,h,h},{0,0,1});
    add_quad(m,{h,-h,-h},{-h,-h,-h},{-h,h,-h},{h,h,-h},{0,0,-1});
    add_quad(m,{h,-h,h},{h,-h,-h},{h,h,-h},{h,h,h},{1,0,0});
    add_quad(m,{-h,-h,-h},{-h,-h,h},{-h,h,h},{-h,h,-h},{-1,0,0});
    add_quad(m,{-h,h,h},{h,h,h},{h,h,-h},{-h,h,-h},{0,1,0});
    add_quad(m,{-h,-h,-h},{h,-h,-h},{h,-h,h},{-h,-h,h},{0,-1,0});
    return m;
}
MeshData make_plane(float size) {
    MeshData m; const float h=size*0.5F;
    add_quad(m,{-h,0,-h},{h,0,-h},{h,0,h},{-h,0,h},{0,1,0});
    return m;
}
MeshData make_uv_sphere(float size,std::uint32_t segments,std::uint32_t rings) {
    MeshData m; const float radius=size*0.5F;
    for(std::uint32_t ring=0;ring<=rings;++ring) {
        const float v=static_cast<float>(ring)/static_cast<float>(rings);
        const float latitude=0.5F*kPi-v*kPi;
        const float ring_radius=std::cos(latitude), y=std::sin(latitude);
        for(std::uint32_t segment=0;segment<=segments;++segment) {
            const float u=static_cast<float>(segment)/static_cast<float>(segments);
            const float longitude=u*2.0F*kPi;
            const Vec3 n{ring_radius*std::sin(longitude),y,ring_radius*std::cos(longitude)};
            add_vertex(m,n*radius,n.normalized(),{u,v});
        }
    }
    const std::uint32_t stride=segments+1;
    for(std::uint32_t ring=0;ring<rings;++ring) for(std::uint32_t segment=0;segment<segments;++segment) {
        const std::uint32_t a=ring*stride+segment,b=a+stride,c=b+1,d=a+1;
        m.indices.insert(m.indices.end(),{a,b,d,d,b,c});
    }
    return m;
}
MeshData make_cylinder(float size,std::uint32_t segments,std::uint32_t height_segments) {
    MeshData m; const float radius=size*0.5F, half=size*0.5F;
    for(std::uint32_t row=0;row<=height_segments;++row) {
        const float v=static_cast<float>(row)/static_cast<float>(height_segments), y=half-v*size;
        for(std::uint32_t segment=0;segment<=segments;++segment) {
            const float u=static_cast<float>(segment)/static_cast<float>(segments),a=u*2.0F*kPi;
            const Vec3 n{std::sin(a),0,std::cos(a)};
            add_vertex(m,{n.x*radius,y,n.z*radius},n,{u,v});
        }
    }
    const std::uint32_t stride=segments+1;
    for(std::uint32_t row=0;row<height_segments;++row) for(std::uint32_t segment=0;segment<segments;++segment) {
        const std::uint32_t a=row*stride+segment,b=a+stride;
        m.indices.insert(m.indices.end(),{a,b,a+1,a+1,b,b+1});
    }
    for(int cap=0;cap<2;++cap) {
        const float y=cap==0?half:-half;
        const Vec3 n=cap==0?Vec3{0,1,0}:Vec3{0,-1,0};
        const std::uint32_t center=static_cast<std::uint32_t>(m.vertices.size());
        add_vertex(m,{0,y,0},n,{0.5F,0.5F});
        const std::uint32_t rim=static_cast<std::uint32_t>(m.vertices.size());
        for(std::uint32_t segment=0;segment<=segments;++segment) {
            const float a=static_cast<float>(segment)/static_cast<float>(segments)*2.0F*kPi;
            add_vertex(m,{std::sin(a)*radius,y,std::cos(a)*radius},n,
                       {0.5F+0.5F*std::sin(a),0.5F+0.5F*std::cos(a)});
        }
        for(std::uint32_t segment=0;segment<segments;++segment) {
            if(cap==0) m.indices.insert(m.indices.end(),{center,rim+segment,rim+segment+1});
            else m.indices.insert(m.indices.end(),{center,rim+segment+1,rim+segment});
        }
    }
    return m;
}
MeshData make_cone(float size,std::uint32_t segments) {
    MeshData m; const float radius=size*0.5F, half=size*0.5F;
    add_vertex(m,{0,half,0},{0,1,0},{0.5F,1});
    for(std::uint32_t segment=0;segment<=segments;++segment) {
        const float u=static_cast<float>(segment)/static_cast<float>(segments),a=u*2.0F*kPi;
        const Vec3 radial{std::sin(a),0,std::cos(a)},n=Vec3{radial.x,1,radial.z}.normalized();
        add_vertex(m,{radial.x*radius,-half,radial.z*radius},n,{u,0});
    }
    for(std::uint32_t segment=0;segment<segments;++segment)
        m.indices.insert(m.indices.end(),{0,segment+1,segment+2});
    const std::uint32_t center=static_cast<std::uint32_t>(m.vertices.size());
    add_vertex(m,{0,-half,0},{0,-1,0},{0.5F,0.5F});
    const std::uint32_t rim=static_cast<std::uint32_t>(m.vertices.size());
    for(std::uint32_t segment=0;segment<=segments;++segment) {
        const float a=static_cast<float>(segment)/static_cast<float>(segments)*2.0F*kPi;
        add_vertex(m,{std::sin(a)*radius,-half,std::cos(a)*radius},{0,-1,0},
                   {0.5F+0.5F*std::sin(a),0.5F+0.5F*std::cos(a)});
    }
    for(std::uint32_t segment=0;segment<segments;++segment)
        m.indices.insert(m.indices.end(),{center,rim+segment+1,rim+segment});
    return m;
}
}
Result<void> MeshData::validate() const {
    if(vertices.empty()) return Result<void>::failure(ErrorCode::InvalidArgument,"Mesh has no vertices");
    if(indices.empty()||indices.size()%3!=0)
        return Result<void>::failure(ErrorCode::InvalidArgument,"Triangle indices must be non-empty and divisible by three");
    for(const MeshVertex& v:vertices)
        if(!v.position.is_finite()||!v.normal.is_finite()||!v.uv.is_finite())
            return Result<void>::failure(ErrorCode::InvalidArgument,"Mesh contains a non-finite vertex attribute");
    for(const std::uint32_t i:indices) if(i>=vertices.size())
        return Result<void>::failure(ErrorCode::InvalidArgument,"Mesh index is outside the vertex buffer");
    return Result<void>::success();
}
void MeshData::recalculate_normals() {
    for(MeshVertex& v:vertices) v.normal=Vec3::zero();
    for(std::size_t i=0;i+2<indices.size();i+=3) {
        const auto a=indices[i],b=indices[i+1],c=indices[i+2];
        if(a>=vertices.size()||b>=vertices.size()||c>=vertices.size()) continue;
        const Vec3 n=(vertices[b].position-vertices[a].position).cross(vertices[c].position-vertices[a].position);
        vertices[a].normal+=n; vertices[b].normal+=n; vertices[c].normal+=n;
    }
    for(MeshVertex& v:vertices) {
        v.normal=v.normal.normalized();
        if(v.normal.length_squared()<1.0e-8F) v.normal={0,1,0};
    }
}
Aabb MeshData::bounds() const {
    Aabb r; if(vertices.empty()) return r;
    const float high=std::numeric_limits<float>::max();
    r.minimum={high,high,high}; r.maximum={-high,-high,-high};
    for(const MeshVertex& v:vertices) {
        r.minimum.x=std::min(r.minimum.x,v.position.x); r.minimum.y=std::min(r.minimum.y,v.position.y);
        r.minimum.z=std::min(r.minimum.z,v.position.z);
        r.maximum.x=std::max(r.maximum.x,v.position.x); r.maximum.y=std::max(r.maximum.y,v.position.y);
        r.maximum.z=std::max(r.maximum.z,v.position.z);
    }
    r.valid=true; return r;
}
Result<MeshData> make_primitive(PrimitiveType type,const PrimitiveOptions& options) {
    const auto valid=validate_options(options);
    if(!valid) return Result<MeshData>::failure(valid.error().code,valid.error().message);
    MeshData mesh;
    switch(type) {
        case PrimitiveType::Cube: mesh=make_cube(options.size); break;
        case PrimitiveType::Plane: mesh=make_plane(options.size); break;
        case PrimitiveType::UvSphere: mesh=make_uv_sphere(options.size,options.radial_segments,options.ring_segments); break;
        case PrimitiveType::Cylinder: mesh=make_cylinder(options.size,options.radial_segments,options.height_segments); break;
        case PrimitiveType::Cone: mesh=make_cone(options.size,options.radial_segments); break;
        default: return Result<MeshData>::failure(ErrorCode::InvalidArgument,"Unknown primitive type");
    }
    const auto status=mesh.validate();
    if(!status) return Result<MeshData>::failure(status.error().code,status.error().message);
    return Result<MeshData>::success(std::move(mesh));
}
} // namespace a3d
