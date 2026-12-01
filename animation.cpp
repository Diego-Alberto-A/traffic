#include "models.h"
#include <stdexcept>

namespace {
using sample=std::array<float,4>;
sample normalize_quaternion(sample q) {
    float norm=0;
    for (float n:q) norm+=n*n;
    if (norm<1e-20f) throw std::runtime_error("Animation contains a zero-length quaternion");
    for (float& n:q) n/=std::sqrt(norm);
    return q;
}

sample sample_channel(const animation_channel& channel, float time) {
    const bool cubic=channel.mode==interpolation::cubic_spline;
    auto value_at=[&](std::size_t i) { return channel.values[i*(cubic?3:1)+(cubic?1:0)]; };
    auto upper=std::upper_bound(channel.times.begin(),channel.times.end(),time);
    if (upper==channel.times.begin()) return value_at(0);
    if (upper==channel.times.end()) return value_at(channel.times.size()-1);
    std::size_t b=std::size_t(upper-channel.times.begin()), a=b-1;
    sample v0=value_at(a), v1=value_at(b), result{};
    if (channel.mode==interpolation::step) return v0;
    float dt=channel.times[b]-channel.times[a];
    float t=(time-channel.times[a])/dt;
    if (cubic) {
        float t2=t*t, t3=t2*t;
        for (int i=0; i<4; ++i)
            result[i]=(2*t3-3*t2+1)*v0[i]+(t3-2*t2+t)*dt*channel.values[a*3+2][i]
                     +(-2*t3+3*t2)*v1[i]+(t3-t2)*dt*channel.values[b*3][i];
    } else if (channel.path==animation_path::rotation) {
        v0=normalize_quaternion(v0); v1=normalize_quaternion(v1);
        float cosine=0;
        for (int i=0; i<4; ++i) cosine+=v0[i]*v1[i];
        if (cosine<0) { for (float& n:v1) n=-n; cosine=-cosine; }
        float w0=1-t,w1=t;
        if (cosine<0.9995f) {
            float angle=std::acos(std::clamp(cosine,-1.0f,1.0f));
            w0=std::sin((1-t)*angle)/std::sin(angle);
            w1=std::sin(t*angle)/std::sin(angle);
        }
        for (int i=0; i<4; ++i) result[i]=w0*v0[i]+w1*v1[i];
    } else {
        for (int i=0; i<4; ++i) result[i]=v0[i]*(1-t)+v1[i]*t;
    }
    return channel.path==animation_path::rotation?normalize_quaternion(result):result;
}
}

void model_instance::bind(const model& source) {
    asset=&source;
    animation_index=-1; animation_time=0; playing=false;
    evaluate_pose();
}

void model_instance::play_animation(std::size_t index, bool repeat) {
    if (!asset || index>=asset->animations.size()) throw std::out_of_range("Animation clip index");
    animation_index=int(index); animation_time=0; loop=repeat; playing=true;
    evaluate_pose();
}

void model_instance::stop_animation() {
    animation_index=-1; animation_time=0; playing=false;
    evaluate_pose();
}

void model_instance::update_animation(float dt) {
    if (!asset || animation_index<0 || !playing) return;
    const float duration=asset->animations.at(animation_index).duration;
    animation_time+=dt*playback_speed;
    if (duration>0 && loop) {
        animation_time=std::fmod(animation_time,duration);
        if (animation_time<0) animation_time+=duration;
    } else {
        if (animation_time>=duration || animation_time<0) playing=false;
        animation_time=std::clamp(animation_time,0.0f,duration);
    }
    evaluate_pose();
}

void model_instance::evaluate_pose() {
    if (!asset) return;
    auto pose=asset->nodes;
    if (animation_index>=0) {
        for (const auto& channel:asset->animations.at(animation_index).channels) {
            auto result=sample_channel(channel,animation_time);
            auto& node=pose.at(channel.node);
            if (channel.path==animation_path::rotation) node.rotation=result;
            else if (channel.path==animation_path::translation) node.translation={result[0],result[1],result[2]};
            else node.scaling={result[0],result[1],result[2]};
        }
    }
    node_world_matrices.resize(pose.size());
    for (int i:asset->node_order) {
        const auto& node=pose[i];
        const mat4 local=node.has_matrix?node.local_matrix:
            mult_ma(translate(node.translation),mult_ma(rotate_quaternion(node.rotation.data()),scale(node.scaling)));
        node_world_matrices[i]=node.parent<0?local:mult_ma(node_world_matrices[node.parent],local);
    }
}

std::vector<mat4> model_instance::joint_matrices(std::size_t mesh_node) const {
    const auto& node=asset->nodes.at(mesh_node);
    if (node.skin<0) return {};
    const auto& skin=asset->skeletons.at(node.skin);
    const mat4 inverse_mesh=inverse_matrix(node_world_matrices.at(mesh_node));
    std::vector<mat4> matrices;
    matrices.reserve(skin.joints.size());
    for (std::size_t i=0; i<skin.joints.size(); ++i)
        matrices.push_back(mult_ma(inverse_mesh,
            mult_ma(node_world_matrices.at(skin.joints[i]),skin.inverse_bind_matrices[i])));
    return matrices;
}
