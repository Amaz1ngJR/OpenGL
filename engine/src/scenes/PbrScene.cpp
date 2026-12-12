#include "SceneFactories.h"
#include "SceneSupport.h"
#include "OffscreenPass.h"
#include <array>
#include <cmath>
#include <glm/gtc/constants.hpp>

using namespace sceneSupport;
namespace {
Mesh makeSphere() {
    constexpr int rings = 32, segments = 64;
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    for (int r = 0; r <= rings; ++r) {
        const float v = static_cast<float>(r) / rings;
        const float latitude = glm::pi<float>() * v;
        for (int s = 0; s <= segments; ++s) {
            const float u = static_cast<float>(s) / segments;
            const float longitude = glm::two_pi<float>() * u;
            const float x = std::cos(longitude), z = std::sin(longitude);
            const float radius = std::sin(latitude);
            // 单位球位置也是法线；切线沿 U 增长，纹理 V 从球底指向球顶。
            vertices.insert(vertices.end(), {radius * x, std::cos(latitude), radius * z,
                                              -z, 0.f, x, u, 1.f - v});
            if (r == rings || s == segments) continue;
            const unsigned int a = r * (segments + 1) + s, b = a + segments + 1;
            if (r > 0) indices.insert(indices.end(), {a, a + 1, b});
            if (r < rings - 1) indices.insert(indices.end(), {a + 1, b + 1, b});
        }
    }
    return Mesh(vertices, {3,3,2}, indices);
}

const char* const mapFiles[] = {"albedo", "normal", "metallic", "roughness", "ao"};
struct Material {
    explicit Material(const std::string& path) {
        for (size_t i = 0; i < maps.size(); ++i)
            maps[i] = std::make_unique<Texture>(path + "/" + mapFiles[i] + ".png", GL_REPEAT, i == 0);
    }
    void bind() const {
        for (size_t i = 0; i < maps.size(); ++i) maps[i]->bind(static_cast<unsigned int>(i));
    }
    std::array<std::unique_ptr<Texture>, 5> maps;
};

const glm::vec3 defaultKey{-2.8f, 2.7f, 4.5f};
const glm::vec3 fillPosition{3.7f, 0.f, 2.6f};
// 初始机位偏左，让材质球出现在画面右侧，避开默认控制面板。
const glm::vec3 defaultEye{-2.2f, 0.f, 12.5f};

class PbrScene final : public CameraScene {
public:
    explicit PbrScene(const std::string& root)
        : shader_(loadShader(root, "pbr")), sphere_(makeSphere()), lamps_(root) {
        const auto path = root + "/resources/textures/pbr/";
        for (const char* name : {"gold", "rusted_iron", "wall", "plastic", "grass"})
            materials_.emplace_back(path + name);
        camera_ = Camera(defaultEye);
    }

    void render(const SceneFrame& frame) override {
        RenderState previous;
        // RenderState 只保留单元 0，此处额外保留材质用到的 1–4 以及绘制绑定。
        GLint bindings[4], program, vao;
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        // 切场景时，旧 program 可能已标记待删，解绑后不能再恢复。
        GLint pendingDeletion = GL_FALSE;
        if (program != 0) glGetProgramiv(program, GL_DELETE_STATUS, &pendingDeletion);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
        for (int i = 0; i < 4; ++i) {
            glActiveTexture(GL_TEXTURE1 + i);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &bindings[i]);
        }
        glDisable(GL_FRAMEBUFFER_SRGB); // 着色器完成色调映射和显示编码。
        glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE);

        const auto view = camera_.GetViewMatrix(), proj = projection(frame);
        shader_->use();
        shader_->setMat4("viewProjection", proj * view);
        shader_->setVec3("eyePosition", camera_.Position);
        shader_->setVec3("lightPosition[0]", keyPosition_);
        shader_->setVec3("lightPosition[1]", fillPosition);
        shader_->setVec3("lightIntensity[0]", glm::vec3(keyIntensity_));
        shader_->setVec3("lightIntensity[1]", glm::vec3(24.f, 27.f, 32.f));
        shader_->setInt("textured", textured_);
        shader_->setInt("normalMapping", normalMapping_);
        if (textured_) {
            for (int i = 0; i < 5; ++i) shader_->setInt(std::string(mapFiles[i]) + "Map", i);
            const glm::vec3 centers[] = {{-2.6f,1.3f,0}, {0,1.3f,0}, {2.6f,1.3f,0},
                                         {-1.3f,-1.3f,0}, {1.3f,-1.3f,0}};
            for (size_t i = 0; i < materials_.size(); ++i) {
                materials_[i].bind();
                drawSphere(centers[i], 1.08f);
            }
        } else {
            for (int row = 0; row < 5; ++row) {
                shader_->setFloat("metallic", row / 4.f);
                for (int col = 0; col < 5; ++col) {
                    shader_->setFloat("roughness", .08f + .92f * col / 4.f);
                    drawSphere({1.65f * (col - 2), 1.65f * (row - 2), 0.f}, .67f);
                }
            }
        }
        lamps_.draw(view, proj, keyPosition_, .24f);
        lamps_.draw(view, proj, fillPosition, .18f);

        for (int i = 0; i < 4; ++i) {
            glActiveTexture(GL_TEXTURE1 + i);
            glBindTexture(GL_TEXTURE_2D, bindings[i]);
        }
        glBindVertexArray(vao);
        glUseProgram(pendingDeletion ? 0 : program);
    }

    void drawControls() override {
        ImGui::Checkbox("Textured materials", &textured_);
        if (textured_) {
            ImGui::Checkbox("Normal mapping", &normalMapping_);
            ImGui::TextWrapped("Top: gold / rusted iron / brick. Bottom: plastic / grass.");
        } else {
            ImGui::TextWrapped("Roughness increases to the right; metallic increases upwards.");
        }
        ImGui::SliderFloat3("Key light position", &keyPosition_.x, -7.f, 7.f);
        ImGui::SliderFloat("Key light intensity", &keyIntensity_, 0.f, 140.f);
        if (ImGui::Button("Reset light position")) keyPosition_ = defaultKey;
        if (ImGui::Button("Reset camera")) camera_ = Camera(defaultEye);
    }

private:
    void drawSphere(const glm::vec3& center, float radius) {
        shader_->setVec3("center", center);
        shader_->setFloat("radius", radius);
        sphere_.draw();
    }

    std::unique_ptr<Shader> shader_;
    Mesh sphere_;
    LightCube lamps_;
    std::vector<Material> materials_;
    glm::vec3 keyPosition_ = defaultKey;
    float keyIntensity_ = 95.f;
    bool textured_ = true, normalMapping_ = true;
};
}

std::unique_ptr<Scene> createPbrScene(const std::string& root) {
    return std::make_unique<PbrScene>(root);
}
