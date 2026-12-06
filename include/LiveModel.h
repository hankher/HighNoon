#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct LiveTransform {
    glm::vec3 position{0}, scale{1};
    glm::quat rotation{1,0,0,0};
    glm::mat4 matrix() const;
};

class LiveModel {
public:
    using Pose = std::vector<LiveTransform>;
    using Matrices = std::vector<glm::mat4>;
    explicit LiveModel(const std::string& path);
    ~LiveModel();
    LiveModel(const LiveModel&) = delete;
    LiveModel& operator=(const LiveModel&) = delete;

    Pose sample(float seconds) const;
    Pose restPose() const;
    struct SkinAudit {
        std::size_t vertices=0, unweighted=0, invalid=0, overFour=0;
        float weightError=0, restBindError=0;
    };
    SkinAudit skinAudit() const;
    void evaluate(const Pose& pose, Matrices& world, const Matrices* overrides = nullptr,
                  const std::vector<bool>* driven = nullptr, int translationRoot = -1) const;
    int find(const std::string& name) const;
    int parent(int node) const;
    glm::vec3 position(const Matrices& world, int node) const;
    glm::vec3 hatCenter(const Matrices& world) const;
    enum class Region { Body, Hat, RightForearm, Count };
    using Visibility = unsigned;
    static constexpr Visibility show(Region region) { return 1u<<static_cast<unsigned>(region); }
    static constexpr Visibility all = (1u<<static_cast<unsigned>(Region::Count))-1;
    struct SurfacePoint {
        unsigned mesh;
        glm::vec3 position, normal;
        float unitsPerPixel;
    };
    std::optional<SurfacePoint> findSurface(const Matrices& world,const glm::mat4& basis,
                                           Visibility visible,glm::vec3 target,float searchPixels) const;
    void draw(GLuint shader, const Matrices& world, const glm::mat4& projection,
              const glm::mat4& basis, Visibility visible, unsigned* dualMeshes=nullptr) const;

    std::size_t triangles() const;
    std::size_t textureBytes() const;
private:
    struct Data;
    std::unique_ptr<Data> data;
};

GLuint buildLiveShader();
