#include "LiveModel.h"
#include <allegro5/allegro.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_memfile.h>
#include <assimp/Importer.hpp>
#include <assimp/GltfMaterial.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <unordered_map>

namespace {
glm::vec3 vector(aiVector3D v) { return {v.x,v.y,v.z}; }
glm::quat quaternion(aiQuaternion q) { return {q.w,q.x,q.y,q.z}; }
glm::mat4 matrix(const aiMatrix4x4& m) {
    return {m.a1,m.b1,m.c1,m.d1,m.a2,m.b2,m.c2,m.d2,
            m.a3,m.b3,m.c3,m.d3,m.a4,m.b4,m.c4,m.d4};
}
std::string canonical(std::string name) {
    const auto colon=name.rfind(':');
    if (colon!=std::string::npos) name.erase(0,colon+1);
    name.erase(std::remove_if(name.begin(),name.end(),[](unsigned char c){return !std::isalnum(c);}),name.end());
    for (auto& c:name) c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return name;
}
template<typename Key,typename Convert,typename Interpolate>
auto sampleKeys(const Key* keys,unsigned count,double time,Convert convert,Interpolate interpolate,
                decltype(convert(keys[0].mValue)) fallback) {
    if (!count) return fallback;
    const auto* next=std::upper_bound(keys,keys+count,time,[](double t,const Key& k){return t<k.mTime;});
    if (next==keys) return convert(next->mValue);
    if (next==keys+count) return convert((next-1)->mValue);
    const auto& previous=*(next-1);
    return interpolate(convert(previous.mValue),convert(next->mValue),
                       float((time-previous.mTime)/(next->mTime-previous.mTime)));
}

struct Vertex {
    glm::vec3 position, normal;
    glm::vec2 uv;
    glm::uvec4 joints{0};
    glm::vec4 weights{0};
};
struct Material {
    glm::vec4 color{1};
    GLuint texture=0, normal=0, packed=0;
    float roughness=.55f, metalness=0, cutoff=0;
};
struct Mesh {
    GLuint vao=0, vertices=0, indices=0;
    struct Range { GLsizei count=0; std::size_t offset=0; };
    std::array<Range,static_cast<unsigned>(LiveModel::Region::Count)> ranges{};
    int node=0;
    Vertex center{};
    unsigned material=0;
    std::vector<int> bones;
    LiveModel::Matrices bind;
    std::vector<Vertex> surfaceVertices;
    std::vector<unsigned> surfaceIndices;
    Mesh()=default;
    Mesh(Mesh&& other) noexcept : vao(other.vao),vertices(other.vertices),indices(other.indices),
        ranges(other.ranges),node(other.node),center(other.center),material(other.material),
        bones(std::move(other.bones)),bind(std::move(other.bind)),
        surfaceVertices(std::move(other.surfaceVertices)),surfaceIndices(std::move(other.surfaceIndices)) {
        other.vao=other.vertices=other.indices=0;
    }
    ~Mesh() {
        glDeleteVertexArrays(1,&vao);
        glDeleteBuffers(1,&vertices);
        glDeleteBuffers(1,&indices);
    }
};

// 將骨骼世界矩陣乘上逆綁定矩陣。含非均勻縮放時使用矩陣蒙皮。
bool skinPalette(const Mesh& mesh,const LiveModel::Matrices& world,glm::mat4* palette,glm::mat4* dual) {
    bool uniformScale=mesh.bones.size()>1;
    for (std::size_t i=0;i<mesh.bones.size();++i) {
        const auto m=palette[i]=world[mesh.bones[i]]*mesh.bind[i];
        if (!uniformScale) continue;
        const glm::vec3 scales{glm::length(glm::vec3(m[0])),glm::length(glm::vec3(m[1])),
                               glm::length(glm::vec3(m[2]))};
        const float scale=(scales.x+scales.y+scales.z)/3;
        if (scale<.00001f || glm::length(scales-glm::vec3(scale))>scale*.006f) {
            uniformScale=false;
            continue;
        }
        const auto rotation=glm::mat3(m)/scale;
        const float error=std::abs(glm::dot(rotation[0],rotation[1]))+
                          std::abs(glm::dot(rotation[0],rotation[2]))+
                          std::abs(glm::dot(rotation[1],rotation[2]));
        if (error>.012f || glm::determinant(rotation)<0) {
            uniformScale=false;
            continue;
        }
        const auto q=glm::normalize(glm::quat_cast(rotation));
        const auto t=glm::quat(0,m[3].x,m[3].y,m[3].z)*q*.5f;
        dual[i]=glm::mat4(glm::vec4(q.x,q.y,q.z,q.w),glm::vec4(t.x,t.y,t.z,t.w),
                          glm::vec4(scale,0,0,0),glm::vec4(0));
    }
    return uniformScale;
}

glm::vec4 skinPoint(const Vertex& v,const glm::mat4* palette,const glm::mat4* dual,bool uniformScale) {
    if (!uniformScale) {
        glm::vec4 point(0);
        for (int i=0;i<4;++i) point+=v.weights[i]*(palette[v.joints[i]]*glm::vec4(v.position,1));
        return point;
    }
    glm::vec4 rotation(0),translation(0);
    float scale=0;
    for (int i=0;i<4;++i) {
        const auto& payload=dual[v.joints[i]];
        const float weight=glm::dot(payload[0],dual[v.joints.x][0])<0 ? -v.weights[i] : v.weights[i];
        rotation+=payload[0]*weight;
        translation+=payload[1]*weight;
        scale+=payload[2].x*v.weights[i];
    }
    const float inverseNorm=1.f/std::sqrt(std::max(glm::dot(rotation,rotation),1e-8f));
    rotation*=inverseNorm;
    translation*=inverseNorm;
    const glm::quat q(rotation.w,rotation.x,rotation.y,rotation.z);
    const auto offset=2.f*(rotation.w*glm::vec3(translation)-translation.w*glm::vec3(rotation)+
                           glm::cross(glm::vec3(rotation),glm::vec3(translation)));
    return {q*(v.position*scale)+offset,1};
}

glm::vec3 closestWeights(glm::vec2 point,const std::array<glm::vec2,3>& corners) {
    const auto u=corners[1]-corners[0],v=corners[2]-corners[0],d=point-corners[0];
    const float area=u.x*v.y-u.y*v.x;
    if (std::abs(area)>1e-6f) {
        const float b=(d.x*v.y-d.y*v.x)/area,c=(u.x*d.y-u.y*d.x)/area;
        if (b>=0 && c>=0 && b+c<=1) return {1.f-b-c,b,c};
    }
    float best=std::numeric_limits<float>::infinity();
    glm::vec3 weights(1,0,0);
    for (unsigned i=0;i<3;++i) {
        const unsigned j=(i+1)%3;
        const auto edge=corners[j]-corners[i];
        const float t=std::clamp(glm::dot(point-corners[i],edge)/std::max(glm::dot(edge,edge),1e-6f),0.f,1.f);
        const auto offset=point-(corners[i]+edge*t);
        const float distance=glm::dot(offset,offset);
        if (distance>=best) continue;
        best=distance;
        weights=glm::vec3(0);
        weights[i]=1.f-t;
        weights[j]=t;
    }
    return weights;
}
struct Node {
    int parent;
    LiveTransform rest;
    const aiNodeAnim* animation=nullptr;
    double ticks=1;
};
GLuint texture(const unsigned char* pixels,int width,int height,bool srgb=true) {
    GLuint id=0;
    glGenTextures(1,&id);
    glBindTexture(GL_TEXTURE_2D,id);
    glTexImage2D(GL_TEXTURE_2D,0,srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    return id;
}
GLuint compile(GLenum type,const char* source) {
    const auto shader=glCreateShader(type);
    glShaderSource(shader,1,&source,nullptr);
    glCompileShader(shader);
    GLint ok=0;
    glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if (ok) return shader;
    char message[4096]{};
    glGetShaderInfoLog(shader,sizeof(message),nullptr,message);
    glDeleteShader(shader);
    throw std::runtime_error(message);
}
}

struct LiveModel::Data {
    Assimp::Importer importer;
    const aiScene* scene=nullptr;
    std::vector<Node> nodes;
    std::unordered_map<std::string,int> original, normalized;
    std::vector<std::pair<const aiNode*,int>> meshOwners;
    std::vector<Mesh> meshes;
    std::vector<Material> materials;
    std::unordered_map<std::string,GLuint> textures;
    std::size_t bytes=0, faces=0;
    ~Data() { for (auto& entry:textures) glDeleteTextures(1,&entry.second); }

    void addNodes(const aiNode& input,int parent) {
        aiVector3D p,s;
        aiQuaternion r;
        input.mTransformation.Decompose(s,r,p);
        const int id=int(nodes.size());
        const std::string name=input.mName.C_Str();
        original.emplace(name,id);
        normalized.emplace(canonical(name),id);
        nodes.push_back({parent,{vector(p),vector(s),quaternion(r)}});
        if (input.mNumMeshes) meshOwners.emplace_back(&input,id);
        for (unsigned i=0;i<input.mNumChildren;++i) addNodes(*input.mChildren[i],id);
    }

    GLuint loadTexture(const std::string& name,bool srgb=true) {
        const auto key=(srgb ? "color:" : "linear:")+name;
        const auto cached=textures.find(key);
        if (cached!=textures.end()) return cached->second;
        const aiTexture* source=scene->GetEmbeddedTexture(name.c_str());
        if (!source) throw std::runtime_error("Missing embedded texture "+name);
        if (source->mHeight) {
            std::vector<unsigned char> pixels(std::size_t(source->mWidth)*source->mHeight*4);
            for (std::size_t i=0;i<pixels.size()/4;++i) {
                const auto& t=source->pcData[i];
                pixels[i*4]=t.r; pixels[i*4+1]=t.g; pixels[i*4+2]=t.b; pixels[i*4+3]=t.a;
            }
            bytes+=pixels.size()*4/3;
            return textures[key]=texture(pixels.data(),source->mWidth,source->mHeight,srgb);
        }
        using File=std::unique_ptr<ALLEGRO_FILE,decltype(&al_fclose)>;
        using Bitmap=std::unique_ptr<ALLEGRO_BITMAP,decltype(&al_destroy_bitmap)>;
        File file(al_open_memfile(source->pcData,source->mWidth,"r"),al_fclose);
        if (!file) throw std::runtime_error("Cannot open texture "+name);
        const int flags=al_get_new_bitmap_flags();
        al_set_new_bitmap_flags(ALLEGRO_MEMORY_BITMAP);
        const std::string extension="."+std::string(source->achFormatHint);
        Bitmap bitmap(al_load_bitmap_flags_f(file.get(),extension.c_str(),ALLEGRO_NO_PREMULTIPLIED_ALPHA),al_destroy_bitmap);
        al_set_new_bitmap_flags(flags);
        if (!bitmap) throw std::runtime_error("Cannot decode texture "+name+" "+extension);
        const int width=al_get_bitmap_width(bitmap.get()), height=al_get_bitmap_height(bitmap.get());
        auto* lock=al_lock_bitmap(bitmap.get(),ALLEGRO_PIXEL_FORMAT_ABGR_8888_LE,ALLEGRO_LOCK_READONLY);
        if (!lock) throw std::runtime_error("Cannot lock texture "+name);
        std::vector<unsigned char> pixels(std::size_t(width)*height*4);
        for (int y=0;y<height;++y) {
            const auto* row=static_cast<const unsigned char*>(lock->data)+std::ptrdiff_t(y)*lock->pitch;
            std::memcpy(pixels.data()+std::size_t(y)*width*4,row,std::size_t(width)*4);
        }
        al_unlock_bitmap(bitmap.get());
        bytes+=pixels.size()*4/3;
        return textures[key]=texture(pixels.data(),width,height,srgb);
    }

    bool belongsToForearm(int node) const {
        for (const char* name:{"rightforearm","lowerarmr"}) {
            const auto root=normalized.find(name);
            if (root==normalized.end()) continue;
            for (int p=node;p>=0;p=nodes[p].parent)
                if (p==root->second) return true;
        }
        return false;
    }

    void addMesh(const aiMesh& input,int node,bool hat) {
        Mesh mesh;
        mesh.node=node;
        mesh.material=input.mMaterialIndex;
        mesh.bones.push_back(node);
        mesh.bind.emplace_back(1);
        std::vector<Vertex> vertices(input.mNumVertices);
        for (unsigned i=0;i<input.mNumVertices;++i) {
            auto& v=vertices[i];
            v.position=vector(input.mVertices[i]);
            v.normal=input.HasNormals() ? vector(input.mNormals[i]) : glm::vec3(0,1,0);
            v.uv=input.HasTextureCoords(0) ? glm::vec2(input.mTextureCoords[0][i].x,input.mTextureCoords[0][i].y) : glm::vec2(0);
        }
        if (input.mNumBones>=96) throw std::runtime_error("More than 95 joints in mesh");
        for (unsigned i=0;i<input.mNumBones;++i) {
            const auto& bone=*input.mBones[i];
            mesh.bones.push_back(original.at(bone.mName.C_Str()));
            mesh.bind.push_back(matrix(bone.mOffsetMatrix));
            for (unsigned j=0;j<bone.mNumWeights;++j) {
                const auto& weight=bone.mWeights[j];
                auto& v=vertices.at(weight.mVertexId);
                for (int slot=0;slot<4;++slot)
                    if (v.weights[slot]==0) {
                        v.joints[slot]=i+1;
                        v.weights[slot]=weight.mWeight;
                        break;
                    }
            }
        }
        for (auto& v:vertices) {
            const float sum=glm::dot(v.weights,glm::vec4(1));
            v.weights=sum>0 ? v.weights/sum : glm::vec4(1,0,0,0);
        }
        if (hat && !vertices.empty()) {
            mesh.center=vertices.front();
            glm::vec3 low=mesh.center.position, high=low;
            for (const auto& v:vertices) {
                low=glm::min(low,v.position);
                high=glm::max(high,v.position);
            }
            mesh.center.position=(low+high)*.5f;
        }
        std::vector<float> armWeight(vertices.size(),0);
        std::vector<bool> armBones;
        for (const int bone:mesh.bones) armBones.push_back(belongsToForearm(bone));
        for (std::size_t i=0;i<vertices.size();++i)
            for (int influence=0;influence<4;++influence)
                if (armBones[vertices[i].joints[influence]])
                    armWeight[i]+=vertices[i].weights[influence];
        std::array<std::vector<unsigned>,static_cast<unsigned>(LiveModel::Region::Count)> regions;
        for (unsigned i=0;i<input.mNumFaces;++i) {
            const auto& face=input.mFaces[i];
            if (face.mNumIndices!=3) continue;
            const float arm=armWeight[face.mIndices[0]]+armWeight[face.mIndices[1]]+armWeight[face.mIndices[2]];
            const auto region=hat ? LiveModel::Region::Hat :
                arm>=1.68f ? LiveModel::Region::RightForearm : LiveModel::Region::Body;
            auto& indices=regions[static_cast<unsigned>(region)];
            indices.insert(indices.end(),face.mIndices,face.mIndices+3);
        }
        std::vector<unsigned> indices;
        for (std::size_t i=0;i<regions.size();++i) {
            mesh.ranges[i]={GLsizei(regions[i].size()),indices.size()*sizeof(unsigned)};
            indices.insert(indices.end(),regions[i].begin(),regions[i].end());
        }
        faces+=indices.size()/3;
        glGenVertexArrays(1,&mesh.vao);
        glBindVertexArray(mesh.vao);
        glGenBuffers(1,&mesh.vertices);
        glBindBuffer(GL_ARRAY_BUFFER,mesh.vertices);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STATIC_DRAW);
        glGenBuffers(1,&mesh.indices);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,mesh.indices);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size()*sizeof(unsigned),indices.data(),GL_STATIC_DRAW);
        const auto attribute=[](GLuint slot,int count,std::size_t offset) {
            glEnableVertexAttribArray(slot);
            glVertexAttribPointer(slot,count,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offset));
        };
        attribute(0,3,offsetof(Vertex,position));
        attribute(1,3,offsetof(Vertex,normal));
        attribute(2,2,offsetof(Vertex,uv));
        glEnableVertexAttribArray(3);
        glVertexAttribIPointer(3,4,GL_UNSIGNED_INT,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,joints)));
        attribute(4,4,offsetof(Vertex,weights));
        mesh.surfaceVertices=std::move(vertices);
        mesh.surfaceIndices=std::move(indices);
        meshes.push_back(std::move(mesh));
    }
};

glm::mat4 LiveTransform::matrix() const {
    return glm::translate(glm::mat4(1),position)*glm::mat4_cast(rotation)*glm::scale(glm::mat4(1),scale);
}
LiveModel::LiveModel(const std::string& path) : data(std::make_unique<Data>()) {
    auto& d=*data;
    d.scene=d.importer.ReadFile(path,aiProcess_Triangulate|aiProcess_GenSmoothNormals|aiProcess_LimitBoneWeights);
    if (!d.scene || !d.scene->mRootNode) throw std::runtime_error(d.importer.GetErrorString());
    d.addNodes(*d.scene->mRootNode,-1);
    // Blender exports the normalization node and armature as separate tracks
    // on the same scene timeline.
    for (unsigned track=0;track<d.scene->mNumAnimations;++track) {
        const auto& animation=*d.scene->mAnimations[track];
        for (unsigned i=0;i<animation.mNumChannels;++i) {
            const auto* channel=animation.mChannels[i];
            auto& node=d.nodes[d.original.at(channel->mNodeName.C_Str())];
            node.animation=channel;
            node.ticks=animation.mTicksPerSecond>0 ? animation.mTicksPerSecond : 1;
        }
    }
    const unsigned char white[]={255,255,255,255};
    d.textures[""]=texture(white,1,1);
    for (unsigned i=0;i<d.scene->mNumMaterials;++i) {
        const auto& m=*d.scene->mMaterials[i];
        Material material;
        aiColor4D color(1,1,1,1);
        if (m.Get(AI_MATKEY_BASE_COLOR,color)!=AI_SUCCESS) m.Get(AI_MATKEY_COLOR_DIFFUSE,color);
        material.color={color.r,color.g,color.b,color.a};
        m.Get(AI_MATKEY_ROUGHNESS_FACTOR,material.roughness);
        m.Get(AI_MATKEY_METALLIC_FACTOR,material.metalness);
        aiString alpha;
        m.Get(AI_MATKEY_GLTF_ALPHAMODE,alpha);
        const std::string mode=alpha.C_Str();
        if (mode=="MASK" || mode=="BLEND") {
            material.cutoff=mode=="MASK" ? .5f : .26f;
            m.Get(AI_MATKEY_GLTF_ALPHACUTOFF,material.cutoff);
        }
        aiString image;
        if (m.GetTexture(aiTextureType_BASE_COLOR,0,&image)!=AI_SUCCESS)
            m.GetTexture(aiTextureType_DIFFUSE,0,&image);
        material.texture=image.length ? d.loadTexture(image.C_Str()) : d.textures.at("");
        if (m.GetTexture(aiTextureType_NORMALS,0,&image)==AI_SUCCESS)
            material.normal=d.loadTexture(image.C_Str(),false);
        if (m.GetTexture(AI_MATKEY_GLTF_PBRMETALLICROUGHNESS_METALLICROUGHNESS_TEXTURE,&image)==AI_SUCCESS)
            material.packed=d.loadTexture(image.C_Str(),false);
        d.materials.push_back(material);
    }
    for (const auto& [owner,node]:d.meshOwners)
        for (unsigned i=0;i<owner->mNumMeshes;++i)
            d.addMesh(*d.scene->mMeshes[owner->mMeshes[i]],node,
                      std::string(owner->mName.C_Str()).find("RT_DetachableHat")!=std::string::npos);
}
LiveModel::~LiveModel()=default;
std::size_t LiveModel::triangles() const { return data->faces; }
std::size_t LiveModel::textureBytes() const { return data->bytes; }
LiveModel::Pose LiveModel::restPose() const {
    Pose pose;
    pose.reserve(data->nodes.size());
    for (const auto& node:data->nodes) pose.push_back(node.rest);
    return pose;
}
LiveModel::SkinAudit LiveModel::skinAudit() const {
    SkinAudit audit;
    Matrices world;
    evaluate(restPose(),world);
    for (const auto& [owner,node]:data->meshOwners) {
        for (unsigned meshIndex=0;meshIndex<owner->mNumMeshes;++meshIndex) {
            const auto& mesh=*data->scene->mMeshes[owner->mMeshes[meshIndex]];
            if (!mesh.HasBones()) continue;
            audit.vertices+=mesh.mNumVertices;
            std::vector<float> sums(mesh.mNumVertices,0.f);
            std::vector<unsigned> counts(mesh.mNumVertices,0);
            for (unsigned i=0;i<mesh.mNumBones;++i) {
                const auto& bone=*mesh.mBones[i];
                const auto joint=data->original.at(bone.mName.C_Str());
                const auto relative=glm::inverse(world[node])*world[joint]*matrix(bone.mOffsetMatrix);
                for (int col=0;col<4;++col)
                    for (int row=0;row<4;++row)
                        audit.restBindError=std::max(audit.restBindError,std::abs(relative[col][row]-(col==row ? 1.f : 0.f)));
                for (unsigned j=0;j<bone.mNumWeights;++j) {
                    const auto& w=bone.mWeights[j];
                    if (w.mVertexId>=mesh.mNumVertices || !std::isfinite(w.mWeight) || w.mWeight<0) {
                        ++audit.invalid;
                        continue;
                    }
                    if (w.mWeight>0) ++counts[w.mVertexId];
                    sums[w.mVertexId]+=w.mWeight;
                }
            }
            for (unsigned i=0;i<mesh.mNumVertices;++i) {
                if (!counts[i]) ++audit.unweighted;
                if (counts[i]>4) ++audit.overFour;
                audit.weightError=std::max(audit.weightError,std::abs(1.f-sums[i]));
            }
        }
    }
    return audit;
}
LiveModel::Pose LiveModel::sample(float seconds) const {
    Pose pose;
    pose.reserve(data->nodes.size());
    for (const auto& node:data->nodes) {
        auto value=node.rest;
        if (const auto* channel=node.animation) {
            const double time=seconds*node.ticks;
            const auto linear=[](glm::vec3 a,glm::vec3 b,float t){return glm::mix(a,b,t);};
            const auto angular=[](glm::quat a,glm::quat b,float t){return glm::normalize(glm::slerp(a,b,t));};
            value.position=sampleKeys(channel->mPositionKeys,channel->mNumPositionKeys,time,vector,linear,value.position);
            value.scale=sampleKeys(channel->mScalingKeys,channel->mNumScalingKeys,time,vector,linear,value.scale);
            value.rotation=sampleKeys(channel->mRotationKeys,channel->mNumRotationKeys,time,quaternion,angular,value.rotation);
        }
        pose.push_back(value);
    }
    return pose;
}
void LiveModel::evaluate(const Pose& pose,Matrices& world,const Matrices* overrides,const std::vector<bool>* driven,int translationRoot) const {
    world.resize(data->nodes.size());
    for (std::size_t i=0;i<world.size();++i) {
        const int p=parent(int(i));
        const auto animated=p<0 ? pose[i].matrix() : world[p]*pose[i].matrix();
        world[i]=driven && (*driven)[i] ? (*overrides)[i] : animated;
        // Keep connected vertices on the same skeletal anchors while Bullet
        // solves each capsule independently.
        if (translationRoot>=0 && driven && (*driven)[i] && int(i)!=translationRoot)
            world[i][3]=animated[3];
    }
}
int LiveModel::find(const std::string& name) const {
    const auto node=data->normalized.find(canonical(name));
    return node==data->normalized.end() ? -1 : node->second;
}
int LiveModel::parent(int node) const { return data->nodes.at(node).parent; }
glm::vec3 LiveModel::position(const Matrices& world,int node) const {
    return node<0 ? glm::vec3(0) : glm::vec3(world[node][3]);
}
glm::vec3 LiveModel::hatCenter(const Matrices& world) const {
    for (const auto& mesh:data->meshes) {
        if (!mesh.ranges[static_cast<unsigned>(Region::Hat)].count) continue;
        glm::vec4 point(0);
        for (int i=0;i<4;++i) {
            const auto index=mesh.center.joints[i];
            point+=mesh.center.weights[i]*world[mesh.bones[index]]*mesh.bind[index]*
                   glm::vec4(mesh.center.position,1);
        }
        return point;
    }
    return {};
}

// 在當前蒙皮三角形查找最近表面，再把命中位置存回網格座標，以便傷痕隨模型變形。
std::optional<LiveModel::SurfacePoint> LiveModel::findSurface(const Matrices& world,const glm::mat4& basis,
                                                             Visibility visible,glm::vec3 target,float searchPixels) const {
    std::optional<SurfacePoint> found;
    float bestScore=std::numeric_limits<float>::infinity();
    const glm::vec2 center(target);
    const glm::vec2 search(searchPixels);
    glm::mat4 palette[96],dual[96];
    for (unsigned id=0;id<data->meshes.size();++id) {
        const auto& mesh=data->meshes[id];
        if (mesh.ranges[static_cast<unsigned>(Region::Hat)].count) continue;
        const bool uniformScale=skinPalette(mesh,world,palette,dual);
        std::vector<glm::vec3> points;
        points.reserve(mesh.surfaceVertices.size());
        for (const auto& vertex:mesh.surfaceVertices)
            points.emplace_back(basis*skinPoint(vertex,palette,dual,uniformScale));
        for (unsigned region=0;region<mesh.ranges.size();++region) {
            if (!(visible&(1u<<region))) continue;
            const auto& range=mesh.ranges[region];
            const auto start=range.offset/sizeof(unsigned);
            for (auto i=start;i<start+range.count;i+=3) {
                const auto a=mesh.surfaceIndices[i], b=mesh.surfaceIndices[i+1], c=mesh.surfaceIndices[i+2];
                const std::array<glm::vec2,3> corners{{glm::vec2(points[a]),glm::vec2(points[b]),glm::vec2(points[c])}};
                const auto low=glm::min(corners[0],glm::min(corners[1],corners[2]));
                const auto high=glm::max(corners[0],glm::max(corners[1],corners[2]));
                if (glm::any(glm::lessThan(high,center-search)) ||
                    glm::any(glm::greaterThan(low,center+search))) continue;
                const auto weights=closestWeights(center,corners);
                const auto sample=points[a]*weights.x+points[b]*weights.y+points[c]*weights.z;
                const auto offset=center-glm::vec2(sample);
                const float distance=glm::dot(offset,offset);
                const float depth=sample.z-target.z;
                const float outside=std::max(0.f,std::abs(depth)-searchPixels);
                const float alphaPenalty=data->materials[mesh.material].cutoff>0 ? 6.f : 0.f;
                const float score=distance-.18f*depth+.09f*outside*outside+alphaPenalty;
                if (distance>searchPixels*searchPixels || score>=bestScore) continue;
                const auto& u=mesh.surfaceVertices[a];
                const auto& v=mesh.surfaceVertices[b];
                const auto& w=mesh.surfaceVertices[c];
                const float bindSize=glm::length(v.position-u.position)+glm::length(w.position-u.position);
                const float size=glm::length(points[b]-points[a])+glm::length(points[c]-points[a]);
                const auto normal=u.normal*weights.x+v.normal*weights.y+w.normal*weights.z;
                if (std::min(bindSize,size)<1e-5f || glm::dot(normal,normal)<1e-5f) continue;
                bestScore=score;
                found=SurfacePoint{id,u.position*weights.x+v.position*weights.y+w.position*weights.z,
                                   glm::normalize(normal),bindSize/size};
            }
        }
    }
    return found;
}

void LiveModel::draw(GLuint shader,const Matrices& world,const glm::mat4& projection,
                     const glm::mat4& basis,Visibility visible,unsigned* dualMeshes) const {
    const auto uniform=[shader](const char* name){return glGetUniformLocation(shader,name);};
    glUniformMatrix4fv(uniform("projection"),1,GL_FALSE,glm::value_ptr(projection));
    glUniformMatrix4fv(uniform("basis"),1,GL_FALSE,glm::value_ptr(basis));
    const GLint joints=uniform("joints[0]"), color=uniform("baseColor"), surface=uniform("surface");
    const GLint maps=uniform("mapFlags"), skinMode=uniform("dualSkinning"), woundMesh=uniform("woundMesh");
    glm::mat4 palette[96], dual[96];
    for (unsigned meshId=0;meshId<data->meshes.size();++meshId) {
        const auto& mesh=data->meshes[meshId];
        bool selected=false;
        for (std::size_t i=0;i<mesh.ranges.size();++i)
            selected=selected || ((visible&(1u<<i)) && mesh.ranges[i].count);
        if (!selected) continue;
        const auto& material=data->materials.at(mesh.material);
        const bool uniformScale=skinPalette(mesh,world,palette,dual);
        if (dualMeshes && uniformScale) ++*dualMeshes;
        glUniform1i(skinMode,uniformScale);
        glUniform1i(woundMesh,meshId);
        glUniformMatrix4fv(joints,GLsizei(mesh.bones.size()),GL_FALSE,
                           glm::value_ptr(uniformScale ? dual[0] : palette[0]));
        glUniform4fv(color,1,glm::value_ptr(material.color));
        glUniform3f(surface,material.roughness,material.metalness,material.cutoff);
        glUniform2i(maps,material.normal!=0,material.packed!=0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D,material.normal);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D,material.packed);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,material.texture);
        glBindVertexArray(mesh.vao);
        for (std::size_t i=0;i<mesh.ranges.size();++i) {
            const auto& range=mesh.ranges[i];
            if ((visible&(1u<<i)) && range.count)
                glDrawElements(GL_TRIANGLES,range.count,GL_UNSIGNED_INT,reinterpret_cast<void*>(range.offset));
        }
    }
}
GLuint buildLiveShader() {
    constexpr auto vertex=R"glsl(#version 330
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in uvec4 bone;
layout(location=4) in vec4 weight;
uniform mat4 projection, basis, joints[96];
uniform bool dualSkinning;
out vec3 n, worldPosition, bindPosition;
out vec2 tex;
vec3 rotateJoint(vec4 r,vec3 v) {
    return v+2.0*cross(r.xyz,cross(r.xyz,v)+r.w*v);
}
void main() {
    vec4 deformed;
    vec3 skinNormal;
    if (dualSkinning) {
        vec4 r=vec4(0), d=vec4(0), reference=joints[bone.x][0];
        float scale=0.0;
        for (int i=0;i<4;++i) {
            mat4 payload=joints[bone[i]];
            float signedWeight=dot(payload[0],reference)<0.0 ? -weight[i] : weight[i];
            r+=payload[0]*signedWeight;
            d+=payload[1]*signedWeight;
            scale+=payload[2].x*weight[i];
        }
        float inverseNorm=inversesqrt(max(dot(r,r),1e-8));
        r*=inverseNorm;
        d*=inverseNorm;
        vec3 translation=2.0*(r.w*d.xyz-d.w*r.xyz+cross(r.xyz,d.xyz));
        deformed=vec4(rotateJoint(r,position*scale)+translation,1.0);
        skinNormal=rotateJoint(r,normal);
    } else {
        mat4 skin=joints[bone.x]*weight.x+joints[bone.y]*weight.y+
                  joints[bone.z]*weight.z+joints[bone.w]*weight.w;
        deformed=skin*vec4(position,1.0);
        skinNormal=mat3(skin)*normal;
    }
    vec4 point=basis*deformed;
    n=mat3(basis)*skinNormal;
    n.y=-n.y;
    worldPosition=vec3(point.x,-point.y,point.z);
    bindPosition=position;
    tex=uv;
    gl_Position=projection*point;
}
)glsl";
    constexpr auto fragment=R"glsl(#version 330
in vec3 n, worldPosition, bindPosition;
in vec2 tex;
uniform sampler2D albedo, normalMap, surfaceMap;
uniform ivec2 mapFlags;
uniform vec4 baseColor;
uniform vec3 surface;
uniform int woundCount, woundMesh;
uniform vec4 woundShape[16], woundDetail[16], woundStyle[16];
out vec4 outputColor;
float woundNoise(vec2 p) {
    return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);
}
void main() {
    vec4 pigment=texture(albedo,tex)*baseColor;
    if (pigment.a<surface.z) discard;
    float wetness=0.0;
    for (int i=0;i<woundCount;++i) {
        vec4 mark=woundShape[i], detail=woundDetail[i], style=woundStyle[i];
        if (woundMesh!=int(style.x)) continue;
        vec3 delta=(bindPosition-mark.xyz)/mark.w;
        if (dot(delta,delta)>3.4 || abs(dot(delta,detail.xyz))>.66) continue;
        vec3 up=abs(detail.y)<.92 ? vec3(0,1,0) : vec3(1,0,0);
        vec3 tangent=normalize(cross(up,detail.xyz));
        vec2 surfaceOffset=vec2(dot(delta,tangent),dot(delta,cross(detail.xyz,tangent)));
        float turn=.39*sin(detail.w);
        vec2 local=mat2(cos(turn),sin(turn),-sin(turn),cos(turn))*surfaceOffset;
        float angle=atan(local.y,local.x);
        float irregular=1.0+.19*sin(3.0*angle+detail.w)+.12*sin(5.0*angle-2.0*detail.w);
        float r=length(local*vec2(1.08,.91));
        float grain=woundNoise(floor(local*12.0)+detail.ww);
        float absorb=(1.0-smoothstep(.55,1.09,r/irregular))*(.68+.27*grain)*style.z;
        float core=1.0-smoothstep(.16,.38,length(local*vec2(1.19,1.43)));
        float fresh=1.0-style.y;
        float streak=(1.0-smoothstep(.045,.15,abs(local.x-.07*sin(local.y*12.0+detail.w))))*
                     smoothstep(.12,.51,-local.y)*(1.0-smoothstep(.64,1.45+style.w*.20,-local.y));
        vec3 stain=mix(vec3(.072,.009,.006),vec3(.18,.017,.012),fresh*(.54+.46*grain));
        pigment.rgb=mix(pigment.rgb,stain+pigment.rgb*vec3(.22,.10,.07),clamp(absorb+streak*.60*style.z,0.0,1.0));
        pigment.rgb=mix(pigment.rgb,vec3(.027,.0035,.0025),core*.86*style.z);
        wetness=max(wetness,max(absorb*.70,streak*.63)*fresh);
    }
    vec3 normal=normalize(n);
    if (mapFlags.x!=0) {
        vec3 px=dFdx(worldPosition), py=dFdy(worldPosition);
        vec2 tx=dFdx(tex), ty=dFdy(tex);
        float determinant=tx.x*ty.y-tx.y*ty.x;
        if (abs(determinant)>1e-8) {
            vec3 tangent=(px*ty.y-py*tx.y)/determinant;
            vec3 bitangent=(py*tx.x-px*ty.x)/determinant;
            vec3 bump=texture(normalMap,tex).xyz*2.0-1.0;
            normal=normalize(normal*bump.z+normalize(tangent)*bump.x+normalize(bitangent)*bump.y);
        }
    }
    vec2 channels=mapFlags.y!=0 ? texture(surfaceMap,tex).gb : vec2(1);
    float metallic=surface.y*channels.y;
    vec3 light=normalize(vec3(-0.54,0.78,0.39));
    vec3 halfWay=normalize(light+vec3(0,0,1));
    float ndl=max(dot(normal,light),0.0);
    float rough=clamp(mix(surface.x*channels.x,.34,wetness),0.15,1.0);
    float gleam=pow(max(dot(normal,halfWay),0.0),mix(82.0,7.0,rough));
    vec3 ambient=mix(vec3(.16,.12,.085),vec3(.29,.34,.40),normal.y*.5+.5);
    float bounce=max(dot(normal,normalize(vec3(.3,-.7,.65))),0.0);
    float rim=pow(1.0-abs(normal.z),2.5)*max(dot(normal,normalize(vec3(.4,.65,-.5))),0.0);
    vec3 value=pigment.rgb*(ambient+vec3(.93,.76,.58)*ndl+
              vec3(.15,.093,.052)*bounce+vec3(.25,.22,.17)*rim)*(1.0-metallic*.45)
              + gleam*mix(vec3(.035),pigment.rgb,metallic)*(.9-rough*.55);
    outputColor=vec4(pow(clamp(value,0.0,1.0),vec3(1.0/2.2)),1.0);
}
)glsl";
    const GLuint program=glCreateProgram();
    try {
        for (const auto& [kind,source]:{std::pair<GLenum,const char*>{GL_VERTEX_SHADER,vertex},
                                       {GL_FRAGMENT_SHADER,fragment}}) {
            const GLuint shader=compile(kind,source);
            glAttachShader(program,shader);
            glDeleteShader(shader);
        }
        glLinkProgram(program);
        GLint ok=0;
        glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if (!ok) {
            char message[4096]{};
            glGetProgramInfoLog(program,sizeof(message),nullptr,message);
            throw std::runtime_error(message);
        }
        return program;
    } catch (...) {
        glDeleteProgram(program);
        throw;
    }
}
