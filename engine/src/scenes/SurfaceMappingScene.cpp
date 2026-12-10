#include "SceneFactories.h"
#include "SceneSupport.h"

using namespace sceneSupport;
namespace {
const glm::vec3 defaultLightPos(-.24f, .92f, 1.7f);

class SurfaceMappingScene final : public CameraScene {
public:
    explicit SurfaceMappingScene(const std::string& root)
        : shader_(loadShader(root, "surface-mapping")),
          quad_({-.85f,-.85f,0, 0,0, .85f,-.85f,0, 1,0,
                 .85f,.85f,0, 1,1, -.85f,.85f,0, 0,1}, {3,2}, {0,1,2,0,2,3}),
          lightCube_(root),
          wall_(root + "/resources/textures/brickwall.jpg", GL_CLAMP_TO_EDGE),
          wallNormal_(root + "/resources/textures/brickwall_normal.jpg", GL_CLAMP_TO_EDGE),
          bricks_(root + "/resources/textures/bricks2.jpg", GL_CLAMP_TO_EDGE),
          bricksDepth_(root + "/resources/textures/bricks2_disp.jpg", GL_CLAMP_TO_EDGE) {
        resetCamera();
        shader_->use();
        shader_->setInt("colorMap", 0);
        shader_->setInt("normalMap", 1);
        shader_->setInt("depthMap", 2);
    }

    void render(const SceneFrame& frame) override {
        State state;
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        const auto proj = projection(frame), view = camera_.GetViewMatrix();
        shader_->use();
        shader_->setMat4("view", view);
        shader_->setMat4("projection", proj);
        shader_->setVec3("viewPos", camera_.Position);
        shader_->setVec3("lightPos", lightPos_);
        shader_->setFloat("depthScale", depthScale_);
        wallNormal_.bind(1);
        bricksDepth_.bind(2);
        draw(wall_, -1.f, 0.f, normalMapping_, false);
        draw(bricks_, 1.f, 25.f, false, parallaxMapping_);

        lightCube_.draw(view, proj, lightPos_, .16f);
    }

    void drawControls() override {
        ImGui::Checkbox("Normal mapping (left)", &normalMapping_);
        ImGui::Checkbox("Parallax mapping (right)", &parallaxMapping_);
        ImGui::SliderFloat("Parallax depth", &depthScale_, 0.f, .12f, "%.3f");
        ImGui::SliderFloat3("Light position", &lightPos_.x, -4.f, 4.f);
        if (ImGui::Button("Reset light position")) lightPos_ = defaultLightPos;
        ImGui::TextWrapped("Left: brickwall.jpg, perturbed lighting normals. Right: bricks2.jpg, view-dependent UV displacement. Move sideways to see the mortar shift.");
        if (ImGui::Button("Reset camera")) resetCamera();
    }

private:
    struct State {
        GLboolean depth = glIsEnabled(GL_DEPTH_TEST), blend = glIsEnabled(GL_BLEND),
                  cull = glIsEnabled(GL_CULL_FACE), mask;
        GLint func, activeTexture;
        State() {
            glGetBooleanv(GL_DEPTH_WRITEMASK, &mask);
            glGetIntegerv(GL_DEPTH_FUNC, &func);
            glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
        }
        ~State() {
            glActiveTexture(activeTexture);
            glDepthMask(mask);
            glDepthFunc(func);
            if (!depth) glDisable(GL_DEPTH_TEST);
            if (blend) glEnable(GL_BLEND);
            if (cull) glEnable(GL_CULL_FACE);
        }
    };

    void resetCamera() { camera_ = Camera(glm::vec3(0, 0, 4.4f)); }
    void draw(const Texture& color, float x, float angle, bool normal, bool parallax) {
        const glm::mat4 model = glm::rotate(glm::translate(glm::mat4(1.f), glm::vec3(x, 0, 0)),
                                            glm::radians(angle), glm::vec3(0, 1, 0));
        shader_->setMat4("model", model);
        shader_->setInt("useNormalMap", normal);
        shader_->setInt("useParallaxMap", parallax);
        color.bind(0);
        quad_.draw();
    }

    std::unique_ptr<Shader> shader_;
    Mesh quad_;
    LightCube lightCube_;
    Texture wall_, wallNormal_, bricks_, bricksDepth_;
    bool normalMapping_ = true, parallaxMapping_ = true;
    float depthScale_ = .075f;
    glm::vec3 lightPos_ = defaultLightPos;
};
}

std::unique_ptr<Scene> createSurfaceMappingScene(const std::string& root) {
    return std::make_unique<SurfaceMappingScene>(root);
}
