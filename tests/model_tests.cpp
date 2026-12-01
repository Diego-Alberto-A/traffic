#include "models.h"
#include "glb_json.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {
int checks=0;
void check(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}
bool near(float a,float b) { return std::abs(a-b)<1e-4f; }
void point(vec3f actual,vec3f expected,const char* message) {
    check(near(actual.x,expected.x)&&near(actual.y,expected.y)&&near(actual.z,expected.z),message);
}
void identity(const mat4& matrix,const char* message) {
    auto expected=identity_matrix();
    for (int i=0; i<16; ++i) check(near(matrix.m[i],expected.m[i]),message);
}
template<class F> void rejects(F action,const char* message) {
    bool rejected=false;
    try { action(); } catch (const std::exception&) { rejected=true; }
    check(rejected,message);
}
}

int main() {
    try {
        transform object;
        object.position={3,4,5}; object.yaw=1.57079632679f; object.scaling={2,3,4};
        object.update_model_matrix();
        point(transform_point(object.model_matrix,{1,0,0}),{3,4,3},"Model matrix must be T * R * S");
        identity(mult_ma(inverse_matrix(object.model_matrix),object.model_matrix),"Matrix inverse");

        auto rig=load_glb("tests/fixtures/rigged.glb");
        check(rig.skeletons.size()==1 && rig.animations.size()==4,"GLB skeleton and clips");
        check(rig.meshes[0][0].buffer.vao==0,"Import must not require a GL context");
        const auto& vertices=rig.meshes[0][0].vertices;
        check(near(vertices[2].weights[0],128.0f/255.0f),"Normalized integer weights");
        point(vertices[5].position,{.25f,2,0},"Interleaved vertex accessor");

        model_instance first,second;
        first.bind(rig); second.bind(rig);
        for (auto matrix:first.joint_matrices(1)) identity(matrix,"Bind pose palette must be identity");
        first.play_animation(0,false); first.update_animation(.5f);
        const float q45=std::sqrt(.5f);
        auto halfway=first.joint_matrices(1);
        point(transform_point(halfway[1],{-.4f,1.8f,0}),{-.4f-q45,.8f+q45,0},"Quaternion shortest-path SLERP");
        for (auto matrix:second.joint_matrices(1)) identity(matrix,"Instances must have independent poses");
        first.update_animation(.5f);
        point(transform_point(first.joint_matrices(1)[1],{-.4f,1.8f,0}),{-1.4f,.8f,0},"Skeleton hierarchy and inverse mesh transform");
        first.update_animation(10);
        check(!first.playing&&near(first.animation_time,2),"Nonlooping clip must hold final pose");
        first.play_animation(0); first.update_animation(2.5f);
        check(near(first.animation_time,.5f),"Looping playback");
        first.playback_speed=-1; first.update_animation(1);
        check(near(first.animation_time,1.5f),"Reverse looping playback");
        first.playback_speed=1;
        first.play_animation(1,false); first.update_animation(.75f);
        point(transform_point(first.node_world_matrices[1],{0,0,0}),{.7f,.2f,0},"STEP interpolation before key");
        first.update_animation(.25f);
        point(transform_point(first.node_world_matrices[1],{0,0,0}),{2.7f,.2f,0},"STEP interpolation at key");
        first.play_animation(2,false); first.update_animation(.5f);
        point(transform_point(first.node_world_matrices[1],{0,0,0}),{1.7f,.2f,0},"Cubic Hermite interpolation");
        first.play_animation(3,false); first.update_animation(.5f);
        point(transform_point(first.joint_matrices(1)[1],{-.4f,1.8f,0}),{-.4f-q45,.8f+q45,0},"Normalized cubic quaternion interpolation");
        first.stop_animation();
        for (auto matrix:first.joint_matrices(1)) identity(matrix,"Stop must restore bind pose");
        rejects([&] {first.play_animation(100);},"Invalid clip must be rejected");

        auto sparse=load_glb("tests/fixtures/sparse.glb",true);
        check(sparse.collision_triangles.size()==1,"Only active scene contributes collision");
        point(sparse.collision_triangles[0].b,{4,3,4},"Sparse accessor and nested node transforms");
        point(sparse.meshes[0][0].vertices[0].normal,{0,0,1},"Generate missing normals");
        check(sparse.meshes[0][0].indices.size()==3,"Nonindexed primitive");
        for (const char* file:{"cycle","out_of_bounds","compressed","bad_skin","truncated"})
            rejects([&] {load_glb(std::string("tests/fixtures/")+file+".glb");},"Malformed/unsupported GLB must be rejected");
        for (const char* invalid:{"{\"a\":1,}","[1e]","[01]","{\"a\":0,\"a\":1}","\"\\uD800\"","[true] garbage"})
            rejects([&] {glb_json::parser(invalid).parse();},"Invalid JSON must be rejected");
        check(glb_json::parser("\"\\uD83D\\uDE00\"").parse().string.size()==4,"UTF-16 surrogate pair decoding");

        std::size_t imported=0;
        for (const char* folder:{"assets/maps","assets/characters"})
            for (const auto& entry:std::filesystem::directory_iterator(folder)) if (entry.path().extension()==".glb") {
                auto asset=load_glb(entry.path().string(),std::string(folder)=="assets/maps");
                check(!asset.meshes.empty(),"Migrated asset has no geometry");
                if (asset.model_id=="atl") check(asset.collision_triangles.size()==496960,"Current map triangle count changed");
                if (asset.model_id=="scene6") check(asset.collision_triangles.size()==150000,"Alternate map triangle count changed");
                ++imported;
            }
        std::cout<<checks<<" checks passed; "<<imported<<" migrated GLB assets imported successfully\n";
        return 0;
    } catch (const std::exception& error) { std::cerr<<"FAIL: "<<error.what()<<"\n"; return 1; }
}
