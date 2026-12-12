#include "SceneFactories.h"
#include "SceneSupport.h"
#include "OffscreenPass.h"
#include <algorithm>

using namespace sceneSupport;
namespace {
// 白色主灯照亮木箱，红/绿/蓝三盏小灯在暗房间的地板上留下彩色光池。
// 光强采用远大于 1 的线性值，平方反比衰减后灯附近仍有巨大的 HDR 亮度，才会触发泛光。
const glm::vec3 lightColors[] = {{16, 15, 14}, {14, 1.6f, 1.3f}, {1.3f, 15, 1.6f}, {1.3f, 1.3f, 16}};
const glm::vec3 lightPositions[] = {{-1.1f, 1.7f, .4f}, {.2f, 2.7f, -2.2f}, {2.1f, 3.1f, -2.0f}, {3.4f, 1.4f, .5f}};
const float lightSizes[] = {.45f, .22f, .3f, .62f};
const float kLightCount = 4;

class BloomScene final : public CameraScene {
public:
    explicit BloomScene(const std::string& root)
        : sceneShader_(loadShader(root, "bloom", "scene")),
          brightShader_(loadShader(root, "bloom", "bright")),
          blurShader_(loadShader(root, "bloom", "blur")),
          combineShader_(loadShader(root, "bloom", "combine")),
          crate_(cubeVertices(true, true), {3,3,2}),
          // 地板是一个 16x16 的大四边形，UV 直接铺 8 份木纹；顶点法线统一朝上。
          floor_({-8,0,-8, 0,1,0, 0,0,  8,0,-8, 0,1,0, 8,0,  8,0,8, 0,1,0, 8,8,
                  -8,0,-8, 0,1,0, 0,0,  8,0,8, 0,1,0, 8,8,  -8,0,8, 0,1,0, 0,8}, {3,3,2}),
          screen_({-1,-1,0,0, 1,-1,1,0, 1,1,1,1, -1,1,0,1}, {2,2}, {0,1,2,0,2,3}),
          wood_(root + "/resources/textures/wood.png", GL_REPEAT, true), lamps_(root) {
        // 参考逆光照片的机位：略高于桌面、向下俯视，能同时看到地板光池和悬浮的灯。
        camera_ = Camera(glm::vec3(0, 2.3f, 6.4f), glm::vec3(0, 1, 0), -90.f, -12.f);
        sceneShader_->use(); sceneShader_->setInt("wood", 0);
        for (int i = 0; i < kLightCount; ++i)
            sceneShader_->setVec3("lightColor[" + std::to_string(i) + "]", lightColors[i]);
        brightShader_->use(); brightShader_->setInt("hdrColor", 0);
        blurShader_->use(); blurShader_->setInt("image", 0);
        combineShader_->use(); combineShader_->setInt("hdrColor", 0); combineShader_->setInt("bloomColor", 1);
    }

    void render(const SceneFrame& frame) override {
        RenderState previous;
        const int w = previous.viewport[2], h = previous.viewport[3];
        if (w <= 0 || h <= 0) return;
        target_.resize(w, h);
        // 泛光在半分辨率上计算：模糊本身是低频操作，降采样后采样范围不变但开销减半，
        // 光晕也会更柔和；合成时用线性过滤放大回窗口尺寸。
        const int bw = std::max(1, w / 2), bh = std::max(1, h / 2);
        blurA_.resize(bw, bh); blurB_.resize(bw, bh);

        // 第一遍：场景光照写入 RGBA16F，超过 1 的亮度不被截断，留给泛光提取。
        glBindFramebuffer(GL_FRAMEBUFFER, target_.fbo); glViewport(0, 0, w, h);
        glDisable(GL_FRAMEBUFFER_SRGB); // 合成阶段手动做显示编码。
        glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST); glDisable(GL_SCISSOR_TEST);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE);
        glClearColor(.01f, .01f, .01f, 1.f); glClearDepth(1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        const auto view = camera_.GetViewMatrix(), proj = projection(frame);
        sceneShader_->use();
        sceneShader_->setMat4("viewProjection", proj * view);
        for (int i = 0; i < kLightCount; ++i)
            sceneShader_->setVec3("lightPos[" + std::to_string(i) + "]", lightPositions[i]);
        wood_.bind(0);
        sceneShader_->setMat4("model", glm::mat4(1.f));
        floor_.draw();
        // 木箱采用不同朝向与尺寸：倾斜的薄板和立在地板上的箱子形成层次，
        // 彩色灯光会把不同侧面染上不同颜色。
        drawCrate({-2.0f, .7f, -1.2f}, {0, 22, 0}, {2.4f, 1.4f, 2.1f});
        drawCrate({-4.3f, 3.1f, -3.2f}, {-18, 28, 14}, {2.8f, .4f, 2.2f});
        drawCrate({2.7f, .9f, -2.6f}, {0, -18, 0}, {1.8f, 1.8f, 1.8f});
        drawCrate({-.3f, .5f, -3.4f}, {0, 8, 0}, {1.0f, 1.0f, 1.0f});
        // 灯泡本身直接输出光色，不做受光计算；它们是画面里最亮的泛光源。
        for (int i = 0; i < kLightCount; ++i)
            lamps_.draw(view, proj, lightPositions[i], lightSizes[i], lightColors[i]);

        // 后续各遍只画屏幕四边形，不参与深度测试也不写深度。
        glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);

        // 第二遍：亮度阈值。只保留超过阈值的部分写入半分辨率纹理，
        // 普通表面不产生光晕；阈值以下的图元仍需由四边形完整覆盖，所以先清空目标。
        glBindFramebuffer(GL_FRAMEBUFFER, blurA_.fbo); glViewport(0, 0, bw, bh);
        glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
        brightShader_->use(); brightShader_->setFloat("threshold", threshold_);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, target_.color);
        screen_.draw();

        // 第三遍：分离高斯模糊。横向与纵向各一次一维卷积，与二维卷积结果相同，
        // 但采样次数从 N*N 降到 2N；每对横/竖在两张半分辨率 FBO 之间乒乓，
        // 同时避免“正在采样的纹理也是当前写入目标”的反馈环路。
        RenderTarget* source = &blurA_;
        RenderTarget* destination = &blurB_;
        for (int pass = 0; pass < blurPasses_; ++pass) {
            for (bool horizontal : {true, false}) {
                glBindFramebuffer(GL_FRAMEBUFFER, destination->fbo);
                glViewport(0, 0, bw, bh);
                glClear(GL_COLOR_BUFFER_BIT);
                blurShader_->use(); blurShader_->setInt("horizontal", horizontal);
                glBindTexture(GL_TEXTURE_2D, source->color);
                screen_.draw();
                std::swap(source, destination);
            }
        }

        // 第四遍：合成。光晕按强度叠加到 HDR 颜色上再做色调映射与伽马编码；
        // 关闭 Bloom 时只跳过叠加，灯仍然亮但不扩散。
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, previous.drawFbo);
        glViewport(previous.viewport[0], previous.viewport[1], w, h);
        combineShader_->use();
        combineShader_->setInt("bloomEnabled", bloomEnabled_);
        combineShader_->setFloat("bloomStrength", bloomStrength_);
        combineShader_->setFloat("exposure", exposure_);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, target_.color);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, source->color);
        screen_.draw();
        // 纹理单元 1 不属于 RenderState 的保存范围，用完显式解绑，避免污染后续场景。
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
    }

    void drawControls() override {
        ImGui::Checkbox("Bloom", &bloomEnabled_);
        ImGui::SliderFloat("Threshold", &threshold_, 0.f, 5.f, "%.2f");
        ImGui::SliderFloat("Bloom strength", &bloomStrength_, 0.f, 3.f, "%.2f");
        ImGui::SliderInt("Blur passes (H + V pairs)", &blurPasses_, 1, 5);
        ImGui::SliderFloat("Exposure", &exposure_, .05f, 5.f, "%.2f");
        ImGui::TextWrapped("Bright areas above the threshold are blurred in two half-resolution ping-pong buffers; the glow is added back in linear HDR space before tone mapping. Disable Bloom to compare with the sharply clipped light cubes.");
        if (ImGui::Button("Reset camera")) camera_ = Camera(glm::vec3(0, 2.3f, 6.4f), glm::vec3(0, 1, 0), -90.f, -12.f);
    }

private:
    void drawCrate(const glm::vec3& position, const glm::vec3& rotation, const glm::vec3& size) {
        glm::mat4 model = glm::translate(glm::mat4(1.f), position);
        model = glm::rotate(model, glm::radians(rotation.x), glm::vec3(1, 0, 0));
        model = glm::rotate(model, glm::radians(rotation.y), glm::vec3(0, 1, 0));
        model = glm::rotate(model, glm::radians(rotation.z), glm::vec3(0, 0, 1));
        model = glm::scale(model, size);
        sceneShader_->setMat4("model", model);
        crate_.draw();
    }
    std::unique_ptr<Shader> sceneShader_, brightShader_, blurShader_, combineShader_;
    Mesh crate_, floor_, screen_;
    Texture wood_;
    LightCube lamps_;
    RenderTarget target_{GL_RGBA16F};
    RenderTarget blurA_{GL_RGBA16F}, blurB_{GL_RGBA16F};
    bool bloomEnabled_ = true;
    float threshold_ = 1.f, bloomStrength_ = .8f, exposure_ = 1.f;
    int blurPasses_ = 3;
};
}

std::unique_ptr<Scene> createBloomScene(const std::string& root) {
    return std::make_unique<BloomScene>(root);
}
