#include "models.h"
#include "glb_json.h"
#include "external/stb_image.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <tuple>

namespace {
using json=glb_json::value;
using bytes=std::vector<unsigned char>;
void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error("GLB: " + message);
}
bytes read_file(const std::filesystem::path& path) {
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    require(bool(file),"cannot open " + path.string());
    auto length=file.tellg();
    require(length>=0 && length<=std::numeric_limits<int>::max(),"file is too large");
    bytes data(static_cast<std::size_t>(length));
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(data.data()),length)),"cannot read " + path.string());
    return data;
}
std::uint32_t u32(const unsigned char* p) {
    return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);
}
const json& ref(const json& root, const char* collection, int index) {
    require(index>=0,std::string("negative ") + collection + " index");
    return root.at(collection).at(std::size_t(index));
}
template<std::size_t N> void read_array(const json& object, const std::string& key, std::array<float,N>& result) {
    if (!object.has(key)) return;
    const auto& a=object.list(key);
    require(a.size()==N,"wrong size for " + key);
    for (std::size_t i=0; i<N; ++i) result[i]=a[i].real();
}
vec3f read_vec3(const json& object, const std::string& key, vec3f fallback) {
    std::array<float,3> a{fallback.x,fallback.y,fallback.z}; read_array(object,key,a);
    return {a[0],a[1],a[2]};
}
std::size_t components(const std::string& type) {
    if (type=="SCALAR") return 1;
    if (type=="VEC2") return 2;
    if (type=="VEC3") return 3;
    if (type=="VEC4" || type=="MAT2") return 4;
    if (type=="MAT3") return 9;
    if (type=="MAT4") return 16;
    throw std::runtime_error("GLB: unknown accessor type " + type);
}
std::size_t component_size(int type) {
    switch(type) { case 5120: case 5121: return 1; case 5122: case 5123: return 2; case 5125: case 5126: return 4; }
    throw std::runtime_error("GLB: unsupported component type");
}
double component(const unsigned char* p, int type, bool normalized) {
    switch(type) {
    case 5120: { auto n=static_cast<std::int8_t>(*p); return normalized?std::max(-1.0,n/127.0):n; }
    case 5121: return normalized?*p/255.0:*p;
    case 5122: { auto n=static_cast<std::int16_t>(std::uint16_t(p[0])|(std::uint16_t(p[1])<<8)); return normalized?std::max(-1.0,n/32767.0):n; }
    case 5123: { auto n=std::uint16_t(p[0])|(std::uint16_t(p[1])<<8); return normalized?n/65535.0:n; }
    case 5125: return u32(p);
    case 5126: { auto bits=u32(p); float n; std::memcpy(&n,&bits,4); require(std::isfinite(n),"non-finite accessor"); return n; }
    }
    throw std::runtime_error("GLB: unsupported component");
}

struct accessor_data {
    std::size_t count=0, width=0;
    int component_type=0;
    std::string type;
    std::vector<double> values;
    const double* at(std::size_t i) const { return values.data()+i*width; }
};

class document {
public:
    json root;
    bytes binary;
    std::filesystem::path directory;
    explicit document(const std::string& path):directory(std::filesystem::path(path).parent_path()) {
        auto file=read_file(path);
        require(file.size()>=20 && u32(file.data())==0x46546c67,"invalid GLB magic");
        require(u32(file.data()+4)==2 && u32(file.data()+8)==file.size(),"invalid GLB version or length");
        std::size_t cursor=12;
        bool has_json=false, has_binary=false;
        while (cursor<file.size()) {
            require(file.size()-cursor>=8,"truncated chunk header");
            auto length=u32(file.data()+cursor), type=u32(file.data()+cursor+4); cursor+=8;
            require(length%4==0 && length<=file.size()-cursor,"invalid chunk length");
            if (!has_json) {
                require(type==0x4e4f534a,"JSON must be the first chunk");
                root=glb_json::parser(std::string_view(reinterpret_cast<char*>(file.data()+cursor),length)).parse();
                has_json=true;
            } else if (type==0x004e4942) {
                require(!has_binary,"duplicate BIN chunk");
                binary.assign(file.begin()+cursor,file.begin()+cursor+length); has_binary=true;
            } else require(type!=0x4e4f534a,"duplicate JSON chunk");
            cursor+=length;
        }
        require(root.at("asset").text("version")=="2.0","only glTF 2.0 is supported");
        for (const auto& extension:root.list("extensionsRequired"))
            throw std::runtime_error("GLB: unsupported required extension " + extension.string);
        const auto& buffers=root.list("buffers");
        require(buffers.size()<=1,"GLB must use one embedded buffer");
        if (!buffers.empty()) {
            require(!buffers[0].has("uri"),"external geometry buffers are not supported in GLB");
            auto declared=std::size_t(buffers[0].integer("byteLength"));
            require(declared<=binary.size() && binary.size()-declared<=3,"invalid BIN byteLength");
            binary.resize(declared);
        }
    }

    const unsigned char* view_data(int index, std::size_t offset, std::size_t count,
                                   std::size_t element_size, std::size_t& stride, bool interleaved) const {
        const auto& view=ref(root,"bufferViews",index);
        require(view.integer("buffer")==0,"invalid buffer index");
        require(!view.has("extensions"),"compressed/extended buffer views are unsupported");
        std::size_t begin=view.integer("byteOffset"), length=view.integer("byteLength");
        require(begin<=binary.size() && length<=binary.size()-begin,"buffer view out of bounds");
        stride=interleaved?std::size_t(view.integer("byteStride",int(element_size))):element_size;
        require(stride>=element_size && offset<=length,"invalid accessor stride/offset");
        if (count) require(element_size<=length-offset && (count-1)<=(length-offset-element_size)/stride,"accessor out of bounds");
        return binary.data()+begin+offset;
    }

    accessor_data accessor(int index, const std::string& expected={}) const {
        const auto& source=ref(root,"accessors",index);
        accessor_data result;
        result.type=source.text("type"); result.width=components(result.type);
        require(expected.empty()||result.type==expected,"wrong accessor type, expected " + expected);
        result.count=source.integer("count"); result.component_type=source.integer("componentType");
        auto size=component_size(result.component_type);
        // Matrix column padding only affects small integer MAT2/MAT3 accessors. Those are not consumed here.
        require(result.type!="MAT2" && result.type!="MAT3","unsupported matrix accessor");
        require(result.count>0 && result.count<=std::numeric_limits<int>::max()/result.width,"invalid accessor count");
        bool normalized=source.flag("normalized");
        result.values.assign(result.count*result.width,0);
        if (source.has("bufferView")) {
            std::size_t stride;
            auto p=view_data(source.integer("bufferView"),source.integer("byteOffset"),result.count,result.width*size,stride,true);
            for (std::size_t i=0; i<result.count; ++i)
                for (std::size_t c=0; c<result.width; ++c)
                    result.values[i*result.width+c]=component(p+i*stride+c*size,result.component_type,normalized);
        } else require(source.has("sparse"),"accessor has neither bufferView nor sparse data");
        if (source.has("sparse")) {
            const auto& sparse=source.at("sparse");
            auto count=std::size_t(sparse.integer("count"));
            require(count>0 && count<=result.count,"invalid sparse count");
            const auto& indices=sparse.at("indices"); const auto& values=sparse.at("values");
            int type=indices.integer("componentType");
            require(type==5121||type==5123||type==5125,"invalid sparse index type");
            auto index_size=component_size(type);
            std::size_t stride;
            auto ip=view_data(indices.integer("bufferView"),indices.integer("byteOffset"),count,index_size,stride,false);
            auto vp=view_data(values.integer("bufferView"),values.integer("byteOffset"),count,result.width*size,stride,false);
            std::size_t previous=0;
            for (std::size_t i=0; i<count; ++i) {
                auto destination=std::size_t(component(ip+i*index_size,type,false));
                require(destination<result.count && (i==0||destination>previous),"invalid sparse index"); previous=destination;
                for (std::size_t c=0; c<result.width; ++c)
                    result.values[destination*result.width+c]=component(vp+(i*result.width+c)*size,result.component_type,normalized);
            }
        }
        return result;
    }

    image_texture image(const json& source) const {
        bytes encoded;
        if (source.has("bufferView")) {
            int index=source.integer("bufferView");
            const auto& view=ref(root,"bufferViews",index);
            std::size_t stride, length=view.integer("byteLength");
            auto p=view_data(index,0,length,1,stride,false);
            encoded.assign(p,p+length);
        } else {
            auto uri=source.text("uri");
            require(!uri.empty() && uri.find(':')==std::string::npos,"image URI must be a local PNG/JPEG path");
            // glTF URI paths may percent-encode spaces and UTF-8 bytes.
            std::string decoded;
            for (std::size_t i=0; i<uri.size(); ++i) {
                if (uri[i]=='%') {
                    require(i+2<uri.size(),"invalid image URI escape");
                    unsigned int byte=0;
                    auto conversion=std::from_chars(uri.data()+i+1,uri.data()+i+3,byte,16);
                    require(conversion.ec==std::errc{} && conversion.ptr==uri.data()+i+3 && byte!=0,"invalid image URI escape");
                    decoded+=char(byte); i+=2;
                } else decoded+=uri[i];
            }
            encoded=read_file(directory/std::filesystem::path(std::u8string(decoded.begin(),decoded.end())));
        }
        require(!encoded.empty() && encoded.size()<=std::numeric_limits<int>::max(),"invalid image data");
        image_texture result;
        int channels;
        stbi_set_flip_vertically_on_load(false); // glTF UVs use a top-left image origin.
        std::unique_ptr<unsigned char,decltype(&stbi_image_free)> pixels(
            stbi_load_from_memory(encoded.data(),int(encoded.size()),&result.width,&result.height,&channels,4),stbi_image_free);
        require(bool(pixels),"cannot decode PNG/JPEG image");
        result.rgba.assign(pixels.get(),pixels.get()+std::size_t(result.width)*result.height*4);
        return result;
    }
};

void load_materials(const document& doc, model& result) {
    for (const auto& image:doc.root.list("images")) result.images.push_back(doc.image(image));
    for (const auto& source:doc.root.list("materials")) {
        material m;
        m.alpha_cutoff=source.has("alphaCutoff")?source.at("alphaCutoff").real():0.5f;
        auto alpha=source.text("alphaMode","OPAQUE");
        require(alpha=="OPAQUE"||alpha=="MASK"||alpha=="BLEND","unknown alpha mode");
        m.blend=alpha=="BLEND"; m.mask=alpha=="MASK";
        if (source.has("pbrMetallicRoughness")) {
            const auto& pbr=source.at("pbrMetallicRoughness");
            read_array(pbr,"baseColorFactor",m.base_color);
            if (pbr.has("baseColorTexture")) {
                const auto& info=pbr.at("baseColorTexture");
                require(info.integer("texCoord")==0 && !info.has("extensions"),"only untransformed TEXCOORD_0 is supported");
                const auto& texture=ref(doc.root,"textures",info.integer("index"));
                m.image=texture.integer("source",-1);
                require(m.image>=0 && std::size_t(m.image)<result.images.size(),"invalid texture source");
                if (texture.has("sampler")) {
                    const auto& sampler=ref(doc.root,"samplers",texture.integer("sampler"));
                    m.min_filter=sampler.integer("minFilter",m.min_filter); m.mag_filter=sampler.integer("magFilter",m.mag_filter);
                    m.wrap_s=sampler.integer("wrapS",m.wrap_s); m.wrap_t=sampler.integer("wrapT",m.wrap_t);
                    require(m.mag_filter==9728||m.mag_filter==9729,"invalid magnification filter");
                    require(m.min_filter==9728||m.min_filter==9729||(m.min_filter>=9984&&m.min_filter<=9987),"invalid minification filter");
                    for (int wrap:{m.wrap_s,m.wrap_t}) require(wrap==33071||wrap==33648||wrap==10497,"invalid wrap mode");
                }
            }
        }
        result.materials.push_back(m);
    }
}

mesh_primitive load_primitive(const document& doc, const json& source, const model& result) {
    require(source.integer("mode",4)==4,"only TRIANGLES primitives are supported");
    require(!source.has("targets"),"morph targets are not supported");
    const auto& attributes=source.at("attributes");
    require(!attributes.has("JOINTS_1") && !attributes.has("WEIGHTS_1"),"at most four joint influences per vertex are supported");
    auto positions=doc.accessor(attributes.integer("POSITION",-1),"VEC3");
    mesh_primitive primitive;
    primitive.material_index=source.integer("material",-1);
    require(primitive.material_index<0||std::size_t(primitive.material_index)<result.materials.size(),"invalid material index");
    primitive.vertices.resize(positions.count);
    for (std::size_t i=0; i<positions.count; ++i) {
        const double* p=positions.at(i);
        primitive.vertices[i].position={float(p[0]),float(p[1]),float(p[2])};
    }
    auto attribute=[&](const std::string& name, const std::string& type, auto assign) {
        if (!attributes.has(name)) return;
        auto data=doc.accessor(attributes.integer(name),type);
        require(data.count==primitive.vertices.size(),"attribute count mismatch");
        for (std::size_t i=0; i<data.count; ++i) assign(primitive.vertices[i],data.at(i));
    };
    attribute("NORMAL","VEC3",[](vertex& v,const double* p) { v.normal={float(p[0]),float(p[1]),float(p[2])}; });
    attribute("TEXCOORD_0","VEC2",[](vertex& v,const double* p) { v.uv={float(p[0]),float(p[1])}; });
    primitive.skinned=attributes.has("JOINTS_0");
    require(primitive.skinned==attributes.has("WEIGHTS_0"),"JOINTS_0 and WEIGHTS_0 must be paired");
    attribute("JOINTS_0","VEC4",[](vertex& v,const double* p) {
        for (int i=0; i<4; ++i) { require(p[i]>=0 && p[i]<=65535 && std::floor(p[i])==p[i],"invalid joint index"); v.joints[i]=float(p[i]); }
    });
    attribute("WEIGHTS_0","VEC4",[](vertex& v,const double* p) {
        double total=0;
        for (int i=0; i<4; ++i) { require(p[i]>=0,"negative joint weight"); total+=p[i]; }
        require(total>1e-12,"zero joint weights");
        for (int i=0; i<4; ++i) v.weights[i]=float(p[i]/total);
    });
    if (source.has("indices")) {
        auto indices=doc.accessor(source.integer("indices"),"SCALAR");
        require(indices.component_type==5121||indices.component_type==5123||indices.component_type==5125,"invalid index component type");
        for (double n:indices.values) {
            require(n>=0 && n<primitive.vertices.size() && std::floor(n)==n,"vertex index out of bounds");
            primitive.indices.push_back(std::uint32_t(n));
        }
    } else {
        primitive.indices.resize(primitive.vertices.size());
        std::iota(primitive.indices.begin(),primitive.indices.end(),0u);
    }
    require(primitive.indices.size()%3==0,"incomplete triangle");
    if (!attributes.has("NORMAL")) {
        for (auto& v:primitive.vertices) v.normal={0,0,0};
        for (std::size_t i=0; i<primitive.indices.size(); i+=3) {
            auto& a=primitive.vertices[primitive.indices[i]]; auto& b=primitive.vertices[primitive.indices[i+1]]; auto& c=primitive.vertices[primitive.indices[i+2]];
            vec3f n=cross_product(basic_sub(b.position,a.position),basic_sub(c.position,a.position));
            for (auto* v:{&a,&b,&c}) v->normal=basic_add(v->normal,n);
        }
        for (auto& v:primitive.vertices) v.normal=normalizado_vector(v.normal);
    }
    return primitive;
}

void load_nodes(const document& doc, model& result) {
    const auto& nodes=doc.root.list("nodes");
    result.nodes.resize(nodes.size());
    std::vector<std::vector<int>> children(nodes.size());
    for (std::size_t i=0; i<nodes.size(); ++i) {
        const auto& source=nodes[i]; auto& node=result.nodes[i];
        node.name=source.text("name"); node.mesh=source.integer("mesh",-1); node.skin=source.integer("skin",-1);
        require(node.mesh<0||std::size_t(node.mesh)<result.meshes.size(),"invalid mesh index");
        node.translation=read_vec3(source,"translation",node.translation);
        node.scaling=read_vec3(source,"scale",node.scaling); read_array(source,"rotation",node.rotation);
        if (source.has("matrix")) {
            require(!source.has("translation")&&!source.has("rotation")&&!source.has("scale"),"node mixes matrix and TRS");
            std::array<float,16> matrix; read_array(source,"matrix",matrix);
            std::copy(matrix.begin(),matrix.end(),node.local_matrix.m); node.has_matrix=true;
        }
        for (const auto& child:source.list("children")) {
            int index=child.integer();
            require(std::size_t(index)<nodes.size() && index!=int(i),"invalid child index");
            require(result.nodes[index].parent<0,"node has multiple parents");
            result.nodes[index].parent=int(i); children[i].push_back(index);
        }
    }
    std::vector<int> state(nodes.size(),0);
    std::function<void(int,int)> visit=[&](int i,int depth) {
        require(depth<=256,"node hierarchy too deep");
        require(state[i]!=1,"cyclic node hierarchy");
        if (state[i]==2) return;
        state[i]=1;
        if (result.nodes[i].parent>=0) visit(result.nodes[i].parent,depth+1);
        state[i]=2; result.node_order.push_back(i);
    };
    for (std::size_t i=0; i<nodes.size(); ++i) visit(int(i),0);
    std::function<void(int)> activate=[&](int i) {
        require(i>=0&&std::size_t(i)<nodes.size(),"invalid scene node");
        if (result.nodes[i].active) return;
        result.nodes[i].active=true;
        for (int child:children[i]) activate(child);
    };
    const auto& scenes=doc.root.list("scenes");
    if (!scenes.empty()) {
        const auto& scene=ref(doc.root,"scenes",doc.root.integer("scene"));
        for (const auto& root:scene.list("nodes")) { int i=root.integer(); require(std::size_t(i)<nodes.size()&&result.nodes[i].parent<0,"scene root has a parent"); activate(i); }
    } else for (std::size_t i=0; i<nodes.size(); ++i) if (result.nodes[i].parent<0) activate(int(i));
}

void load_skeletons(const document& doc, model& result) {
    for (const auto& source:doc.root.list("skins")) {
        skeleton skin; skin.name=source.text("name");
        for (const auto& joint:source.list("joints")) {
            int index=joint.integer(); require(std::size_t(index)<result.nodes.size(),"joint node out of bounds"); skin.joints.push_back(index);
        }
        require(!skin.joints.empty(),"empty skeleton");
        skin.inverse_bind_matrices.assign(skin.joints.size(),identity_matrix());
        if (source.has("inverseBindMatrices")) {
            auto matrices=doc.accessor(source.integer("inverseBindMatrices"),"MAT4");
            require(matrices.component_type==5126 && matrices.count==skin.joints.size(),"invalid inverse bind matrices");
            for (std::size_t i=0; i<matrices.count; ++i)
                for (int c=0; c<16; ++c) skin.inverse_bind_matrices[i].m[c]=float(matrices.at(i)[c]);
        }
        result.skeletons.push_back(std::move(skin));
    }
    for (const auto& node:result.nodes) if (node.skin>=0) {
        require(std::size_t(node.skin)<result.skeletons.size() && node.mesh>=0,"invalid mesh skin");
        auto joint_count=result.skeletons[node.skin].joints.size();
        for (const auto& primitive:result.meshes[node.mesh]) {
            require(primitive.skinned,"skinned node has no JOINTS_0/WEIGHTS_0");
            for (const auto& v:primitive.vertices)
                for (float joint:v.joints) require(joint<joint_count,"joint attribute outside skin palette");
        }
    }
}

void load_animations(const document& doc, model& result) {
    for (const auto& source:doc.root.list("animations")) {
        animation_clip clip; clip.name=source.text("name","animation_"+std::to_string(result.animations.size()));
        for (const auto& channel:source.list("channels")) {
            const auto& target=channel.at("target");
            animation_channel output; output.node=target.integer("node",-1);
            require(output.node>=0&&std::size_t(output.node)<result.nodes.size(),"animation target out of bounds");
            require(!result.nodes[output.node].has_matrix,"animated node must use TRS");
            auto path=target.text("path");
            if (path=="translation") output.path=animation_path::translation;
            else if (path=="rotation") output.path=animation_path::rotation;
            else if (path=="scale") output.path=animation_path::scale;
            else throw std::runtime_error("GLB: morph weight animation is not supported");
            for (const auto& previous:clip.channels)
                require(previous.node!=output.node || previous.path!=output.path,"duplicate animation target");
            const auto& sampler=source.at("samplers").at(std::size_t(channel.integer("sampler")));
            auto mode=sampler.text("interpolation","LINEAR");
            if (mode=="LINEAR") output.mode=interpolation::linear;
            else if (mode=="STEP") output.mode=interpolation::step;
            else if (mode=="CUBICSPLINE") output.mode=interpolation::cubic_spline;
            else throw std::runtime_error("GLB: unknown animation interpolation " + mode);
            auto times=doc.accessor(sampler.integer("input"),"SCALAR");
            auto values=doc.accessor(sampler.integer("output"),path=="rotation"?"VEC4":"VEC3");
            require(times.component_type==5126 && values.component_type==5126,"animation accessors must be floats");
            require(values.count==times.count*(output.mode==interpolation::cubic_spline?3:1),"animation sample count mismatch");
            for (double time:times.values) {
                float t=float(time);
                require(t>=0 && (output.times.empty()||t>output.times.back()),"animation times must increase strictly");
                output.times.push_back(t);
            }
            for (std::size_t i=0; i<values.count; ++i) {
                std::array<float,4> sample{};
                for (std::size_t c=0; c<values.width; ++c) sample[c]=float(values.at(i)[c]);
                output.values.push_back(sample);
            }
            clip.duration=std::max(clip.duration,output.times.back()); clip.channels.push_back(std::move(output));
        }
        require(!clip.channels.empty(),"animation contains no channels");
        result.animations.push_back(std::move(clip));
    }
}
}

model load_glb(const std::string& path, bool build_collision) {
    try {
        document doc(path);
        model result; result.model_id=std::filesystem::path(path).stem().string();
        load_materials(doc,result);
        for (const auto& mesh:doc.root.list("meshes")) {
            std::vector<mesh_primitive> primitives;
            for (const auto& source:mesh.list("primitives")) primitives.push_back(load_primitive(doc,source,result));
            result.meshes.push_back(std::move(primitives));
        }
        load_nodes(doc,result); load_skeletons(doc,result); load_animations(doc,result);
        if (build_collision) {
            model_instance bind_pose; bind_pose.bind(result);
            for (std::size_t n=0; n<result.nodes.size(); ++n) {
                const auto& node=result.nodes[n];
                if (!node.active||node.mesh<0) continue;
                require(node.skin<0,"static map collision cannot use a skinned mesh");
                for (const auto& primitive:result.meshes[node.mesh]) {
                    for (std::size_t i=0; i<primitive.indices.size(); i+=3) {
                        vec3f points[3];
                        for (int k=0; k<3; ++k) points[k]=transform_point(bind_pose.node_world_matrices[n],primitive.vertices[primitive.indices[i+k]].position);
                        auto [a,b,c]=std::tuple{points[0],points[1],points[2]};
                        result.collision_triangles.push_back({a,b,c,
                            std::min({a.x,b.x,c.x}),std::max({a.x,b.x,c.x}),std::min({a.z,b.z,c.z}),std::max({a.z,b.z,c.z}),
                            std::min({a.y,b.y,c.y}),std::max({a.y,b.y,c.y})});
                    }
                }
            }
        }
        return result;
    } catch (const std::exception& error) {
        throw std::runtime_error(path + ": " + error.what());
    }
}
