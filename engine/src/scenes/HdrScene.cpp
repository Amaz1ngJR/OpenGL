#include "SceneFactories.h"
#include "SceneSupport.h"
#include "OffscreenPass.h"

using namespace sceneSupport;
namespace {
const glm::vec3 defaultKeyPosition(0.f, .7f, -7.2f);
const glm::vec3 lightColors[] = {{80, 68, 48}, {2, 4, 12}, {8, 1.5f, 1}};

class HdrScene final : public CameraScene {
public:
    explicit HdrScene(const std::string& root)
        : sceneShader_(loadShader(root, "hdr", "tunnel")), screenShader_(loadShader(root, "hdr", "screen")),
          tunnel_(cubeVertices(true), {3,3}),
          screen_({-1,-1,0,0, 1,-1,1,0, 1,1,1,1, -1,1,0,1}, {2,2}, {0,1,2,0,2,3}),
          wood_(root + "/resources/textures/wood.png", GL_REPEAT, true), lamps_(root) {
        sceneShader_->use(); sceneShader_->setInt("wood", 0);
        for (int i = 0; i < 3; ++i)
            sceneShader_->setVec3("lightColor[" + std::to_string(i) + "]", lightColors[i]);
        screenShader_->use(); screenShader_->setInt("hdrColor", 0);
    }

    void render(const SceneFrame& frame) override {
        RenderState previous;
        const int w = previous.viewport[2], h = previous.viewport[3];
        if (w <= 0 || h <= 0) return;
        target_.resize(w, h);
        glBindFramebuffer(GL_FRAMEBUFFER, target_.fbo);
        glViewport(0, 0, w, h);
        glDisable(GL_FRAMEBUFFER_SRGB); // 第二遍手动进行显示编码。
        glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST); glDisable(GL_SCISSOR_TEST);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE);
        glClearColor(.01f, .01f, .01f, 1.f); glClearDepth(1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const auto view = camera_.GetViewMatrix(), proj = projection(frame);
        sceneShader_->use();
        sceneShader_->setMat4("viewProjection", proj * view);
        sceneShader_->setMat4("model", glm::scale(glm::mat4(1.f), glm::vec3(6, 4, 18)));
        for (int i = 0; i < 3; ++i)
            sceneShader_->setVec3("lightPos[" + std::to_string(i) + "]", positions_[i]);
        wood_.bind(0);
        tunnel_.draw();
        for (int i = 0; i < 3; ++i) lamps_.draw(view, proj, positions_[i], .18f, lightColors[i]);

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, previous.drawFbo);
        glViewport(previous.viewport[0], previous.viewport[1], w, h);
        glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
        screenShader_->use();
        screenShader_->setInt("toneMapping", toneMapping_);
        screenShader_->setFloat("exposure", exposure_);
        glBindTexture(GL_TEXTURE_2D, target_.color);
        screen_.draw();
    }

    void drawControls() override {
        ImGui::Checkbox("HDR tone mapping", &toneMapping_);
        if (toneMapping_) ImGui::SliderFloat("Exposure", &exposure_, .05f, 5.f, "%.2f");
        ImGui::TextWrapped("Toggle tone mapping to compare with clipped highlights. Lower exposure to see the wood grain around the far light.");
        ImGui::SliderFloat3("Key light position", &positions_[0].x, -8.f, 8.f);
        if (ImGui::Button("Reset light position")) positions_[0] = defaultKeyPosition;
        if (ImGui::Button("Reset camera")) camera_ = Camera(glm::vec3(0,0,3));
    }

private:
    std::unique_ptr<Shader> sceneShader_, screenShader_;
    Mesh tunnel_, screen_;
    Texture wood_;
    LightCube lamps_;
    RenderTarget target_{GL_RGBA16F};
    glm::vec3 positions_[3] = {defaultKeyPosition, {-2, -.6f, -1}, {2, .3f, -3}};
    bool toneMapping_ = true;
    float exposure_ = 1.f;
};
}

std::unique_ptr<Scene> createHdrScene(const std::string& root) {
    return std::make_unique<HdrScene>(root);
}
