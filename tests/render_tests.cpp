#include "engine_3d.h"
#include <SDL3/SDL_main.h>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using pixels=std::vector<unsigned char>;
pixels capture(const renderer_resources& renderer,const model_instance& instance,const mat4& vp) {
    glClearColor(.06f,.07f,.09f,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    Draw3D(renderer,instance,vp);
    pixels image(256*256*4);
    glReadPixels(0,0,256,256,GL_RGBA,GL_UNSIGNED_BYTE,image.data());
    if (glGetError()!=GL_NO_ERROR) throw std::runtime_error("OpenGL rendering error");
    return image;
}
void save(const char* path,const pixels& image) {
    std::ofstream file(path,std::ios::binary); file<<"P6\n256 256\n255\n";
    for (int y=255; y>=0; --y) for (int x=0; x<256; ++x)
        file.write(reinterpret_cast<const char*>(image.data()+(y*256+x)*4),3);
}
}

int main(int, char**) {
    window_context window{};
    renderer_resources renderer{};
    model rig,golden;
    try {
        window=init(256,256,"Shell3D GPU skinning test"); SDL_HideWindow(window.window);
        toggle_3d();
        renderer=createRenderer();
        rig=load_glb("tests/fixtures/rigged.glb");
        golden=load_glb("tests/fixtures/rigged.glb");
        model_instance animated; animated.bind(rig);
        animated.world_transform.position={-.25f,0,0}; animated.world_transform.scaling={1.2f,.8f,1};
        animated.world_transform.update_model_matrix();
        const mat4 vp=mult_ma(perspective(.8f,1,.1f,100),look_at({.1f,1,5},{.1f,1,0},{0,1,0}));
        animated.play_animation(0,false); animated.update_animation(1);
        auto palette=animated.joint_matrices(1);
        for (auto& vertex:golden.meshes[0][0].vertices) {
            mat4 blended{};
            for (int influence=0; influence<4; ++influence)
                for (int component=0; component<16; ++component)
                    blended.m[component]+=vertex.weights[influence]*palette.at(std::size_t(vertex.joints[influence])).m[component];
            vertex.position=transform_point(blended,vertex.position);
        }
        golden.nodes[1].skin=-1; golden.meshes[0][0].skinned=false;
        model_instance cpu_reference; cpu_reference.bind(golden); cpu_reference.world_transform=animated.world_transform;
        upload_model(rig); upload_model(golden);
        auto deformed=capture(renderer,animated,vp);
        auto expected=capture(renderer,cpu_reference,vp);
        animated.stop_animation();
        auto bind_pose=capture(renderer,animated,vp);
        int reference_differences=0,animation_differences=0,foreground=0;
        for (std::size_t i=0; i<deformed.size(); i+=4) {
            if (deformed[i]>80) ++foreground;
            bool mismatch=false,changed=false;
            for (int c=0; c<3; ++c) {
                if (std::abs(int(deformed[i+c])-int(expected[i+c]))>2) mismatch=true;
                if (std::abs(int(deformed[i+c])-int(bind_pose[i+c]))>2) changed=true;
            }
            reference_differences+=mismatch; animation_differences+=changed;
        }
        save("build/rig_bind_pose.ppm",bind_pose); save("build/rig_animated.ppm",deformed);
        if (foreground<100 || animation_differences<100 || reference_differences>20)
            throw std::runtime_error("GPU skinning pixels do not match CPU reference, or animation did not deform mesh");
        std::cout<<"GPU skinning passed: "<<animation_differences<<" pixels changed; "<<reference_differences<<" pixels differ from CPU reference\n";
        // Verify the separate UI draw restores depth/blend state and has no GL errors.
        auto quad=create_screen_quad(); DrawOverlay(renderer,quad,renderer.white_texture); CleanUp(quad);
        if (!glIsEnabled(GL_DEPTH_TEST)||glIsEnabled(GL_BLEND)||glGetError()!=GL_NO_ERROR) throw std::runtime_error("Overlay state regression");
        GLuint orientation_texture=0;
        glGenTextures(1,&orientation_texture); glBindTexture(GL_TEXTURE_2D,orientation_texture);
        const unsigned char corners[]={255,0,0,255, 0,255,0,255, 0,0,255,255, 255,255,0,255};
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,2,2,0,GL_RGBA,GL_UNSIGNED_BYTE,corners);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        auto gltf_quad=create_screen_quad(true);
        DrawOverlay(renderer,gltf_quad,orientation_texture);
        unsigned char top[4],bottom[4];
        glReadPixels(32,224,1,1,GL_RGBA,GL_UNSIGNED_BYTE,top);
        glReadPixels(32,32,1,1,GL_RGBA,GL_UNSIGNED_BYTE,bottom);
        if (top[0]<=top[2] || bottom[2]<=bottom[0] || glGetError()!=GL_NO_ERROR)
            throw std::runtime_error("GLB overlay texture is vertically inverted");
        CleanUp(gltf_quad); glDeleteTextures(1,&orientation_texture);
        CleanUp(rig); CleanUp(golden); cleanup(renderer,window);
        return 0;
    } catch (const std::exception& error) {
        std::cerr<<"FAIL: "<<error.what()<<"\n";
        if (window.gl_context) { CleanUp(rig); CleanUp(golden); cleanup(renderer,window); }
        return 1;
    }
}
