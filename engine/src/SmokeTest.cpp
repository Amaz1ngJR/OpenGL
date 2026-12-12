#include "SmokeTest.h"
#include "Scene.h"
#include "scenes/OrbitalPhase.h"
#include "ModelScene.h"
#include "scenes/SceneFactories.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
// 通过真实 ImGui 鼠标事件点击面板顶部的指定行（含等高的折叠标题）。
void toggleCheckbox(Scene& scene, int index = 0) {
    ImVec2 checkbox;
    for (int step = 0; step < 4; ++step) {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        if (step > 0) ImGui::GetIO().AddMousePosEvent(checkbox.x, checkbox.y);
        if (step == 2) ImGui::GetIO().AddMouseButtonEvent(0, true);
        if (step == 3) ImGui::GetIO().AddMouseButtonEvent(0, false);
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2(360, 500));
        ImGui::Begin("Checkbox control test");
        checkbox = ImGui::GetCursorScreenPos();
        checkbox.x += 5;
        checkbox.y += 5 + index * ImGui::GetFrameHeightWithSpacing();
        scene.drawControls();
        ImGui::End();
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }
}
}

// 在真实 OpenGL 上下文下反复创建/绘制/销毁所有场景，检查 GL 错误和非空画面。
void smokeTest(GLFWwindow* window, const std::string& root, const std::string& modelPath) {
    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    if (width <= 0 || height <= 0) throw std::runtime_error("No drawable framebuffer");
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
    // Different rates must stay continuous when their OWN phase crosses 360.
    for(double multiplier : {4.15,1.62,1.0,.53,.30,.20,.14,.11,365.25/27.32}) {
        solarSystem::OrbitalPhase phase;
        phase.degrees=359.99;
        double rate=3.6*multiplier,dt=.016;
        double before=phase.radians();
        phase.advance(dt,rate);
        double distance=std::hypot(std::sin(phase.radians())-std::sin(before),
                                   std::cos(phase.radians())-std::cos(before));
        if(distance>rate*dt*.01745329252+1e-5)
            throw std::runtime_error("Orbit phase jumped at wrap boundary");
        double saved=phase.degrees;
        phase.advance(0,rate*4); // changing speed alone must not move the body
        phase.advance(10,0); // pause
        if(std::abs(phase.degrees-saved)>1e-9)
            throw std::runtime_error("Orbit phase changed on pause/speed adjustment");
        phase.advance(1000000,rate);
        if(!std::isfinite(phase.degrees) || phase.degrees<0 || phase.degrees>=360)
            throw std::runtime_error("Long-running orbit phase out of range");
    }
    std::cout << "PASS orbital phase continuity, speed change and pause\n";
    for (int round = 0; round < 3; ++round) {
        for (int index = 0; index < static_cast<int>(availableScenes().size()); ++index) {
            auto scene = index == 1 && !modelPath.empty() ? createModelScene(root, modelPath) : createScene(index, root);
            glViewport(0, 0, width, height);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            scene->render({1.0f, .016f, static_cast<float>(width) / height});
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            size_t colored = 0;
            for (size_t p = 0; p < pixels.size(); p += 4)
                if (pixels[p] || pixels[p + 1] || pixels[p + 2]) ++colored;
            // 模型预览尚未选文件时与空场景一样仅清屏，不伪造默认模型。
            const bool emptyScene = index == 0 || (index == 1 && modelPath.empty());
            if ((emptyScene && colored != 0) || (!emptyScene && colored == 0))
                throw std::runtime_error(std::string("Unexpected framebuffer: ") + availableScenes()[index].name);
            if (index == 7 || index == 8) {
                // 不只检查是否有像素，还要检查深度卡片和模板描边的教学结果。
                size_t orange = 0, green = 0, blue = 0, yellow = 0;
                for (size_t p = 0; p < pixels.size(); p += 4) {
                    const int r = pixels[p], g = pixels[p+1], b = pixels[p+2];
                    if (r > 240 && g > 70 && g < 110 && b < 40) ++orange;
                    if (r < 50 && g > 210 && b < 110) ++green;
                    if (r < 50 && g > 95 && g < 135 && b > 240) ++blue;
                    if (r > 240 && g > 145 && g < 185 && b < 40) ++yellow;
                }
                if (index == 7 && (orange == 0 || green != 0 || blue != 0))
                    throw std::runtime_error("LESS must show the closer orange card and reject equal/farther cards");
                if (index == 8) {
                    std::vector<unsigned char> stencilPixels(static_cast<size_t>(width) * height);
                    glReadPixels(0, 0, width, height, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE, stencilPixels.data());
                    size_t marked = 0;
                    for (auto value : stencilPixels) if (value == 1) ++marked;
                    if (yellow == 0 || marked == 0)
                        throw std::runtime_error("Stencil outline or reference mask missing");
                }
            }
            if (index == 6) {
                // 先在 time=1 时绘制并记下光源矩阵与颜色。
                scene->render({1.0f, .016f, static_cast<float>(width) / height});
                GLint program = 0;
                glGetIntegerv(GL_CURRENT_PROGRAM, &program);
                const GLint modelLocation = glGetUniformLocation(program, "model");
                const GLint colorLocation = glGetUniformLocation(program, "lightColor");
                GLfloat previousModel[16]{}, previousColor[3]{};
                glGetUniformfv(program, modelLocation, previousModel);
                glGetUniformfv(program, colorLocation, previousColor);

                toggleCheckbox(*scene);
                for (float time : {2.0f, 3.0f}) {
                    scene->render({time, .016f, static_cast<float>(width) / height});
                    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
                    GLfloat model[16]{}, color[3]{};
                    glGetUniformfv(program, glGetUniformLocation(program, "model"), model);
                    glGetUniformfv(program, glGetUniformLocation(program, "lightColor"), color);
                    for (int component = 0; component < 16; ++component)
                        if (std::abs(model[component] - previousModel[component]) > .001f)
                            throw std::runtime_error("Paused light position changed");
                    for (int component = 0; component < 3; ++component)
                        if (std::abs(color[component] - previousColor[component]) > .001f)
                            throw std::runtime_error("Paused light color changed");
                }
                // 取消暂停后时间恢复推进，模型矩阵中的光源位置应继续绕圈。
                toggleCheckbox(*scene);
                scene->render({4.0f, .016f, static_cast<float>(width) / height});
                glGetIntegerv(GL_CURRENT_PROGRAM, &program);
                GLfloat resumedModel[16]{}, resumedColor[3]{};
                glGetUniformfv(program, glGetUniformLocation(program, "model"), resumedModel);
                glGetUniformfv(program, glGetUniformLocation(program, "lightColor"), resumedColor);
                // 暂停两秒不计入动画；恢复这一帧时有效动画时间应是 2 秒，而不是全局 4 秒。
                if (std::abs(resumedModel[12] - std::sin(2.f * .8f) * 2.f) > .001f ||
                    std::abs(resumedModel[14] - std::cos(2.f * .8f) * 2.f) > .001f ||
                    std::abs(resumedColor[0] - (.5f + .5f * std::sin(2.f * 2.f))) > .001f ||
                    std::abs(resumedColor[1] - (.5f + .5f * std::sin(2.f * .7f))) > .001f ||
                    std::abs(resumedColor[2] - (.5f + .5f * std::sin(2.f * 1.3f))) > .001f)
                    throw std::runtime_error("Light animation did not resume from paused time");
            }
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();
            ImGui::Begin("Scene smoke test");
            for (int option = 0; option < static_cast<int>(availableScenes().size()); ++option)
                ImGui::RadioButton(availableScenes()[option].name, option == index);
            scene->drawControls();
            ImGui::End();
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            // 删除当前绑定的程序前解绑，避免 ImGui 下一帧恢复已删除的 program。
            glUseProgram(0);
            glBindVertexArray(0);
            scene.reset();
            if (glGetError() != GL_NO_ERROR)
                throw std::runtime_error(std::string("OpenGL error: ") + availableScenes()[index].name);
            std::cout << "PASS " << round + 1 << ": " << availableScenes()[index].name << '\n';
        }
    }
    {
        auto scene = createSurfaceMappingScene(root);
        const int w = std::min(640, width), h = std::min(360, height);
        auto capture = [&] {
            std::vector<unsigned char> image(w * h * 4);
            glViewport(0, 0, w, h);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            scene->render({1.f, .016f, float(w) / h});
            glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, image.data());
            return image;
        };
        GLuint query = 0, triangles = 0;
        glGenQueries(1, &query);
        glBeginQuery(GL_PRIMITIVES_GENERATED, query);
        const auto both = capture();
        glEndQuery(GL_PRIMITIVES_GENERATED);
        glGetQueryObjectuiv(query, GL_QUERY_RESULT, &triangles);
        glDeleteQueries(1, &query);
        // 两面砖墙各两个三角形，光源立方体十二个；错误的顶点步长会产生多余三角形。
        if (triangles != 16) throw std::runtime_error("Surface mapping light cube triangle count is incorrect");
        toggleCheckbox(*scene);
        const auto parallaxOnly = capture();
        toggleCheckbox(*scene, 1);
        const auto neither = capture();
        size_t normalChanges = 0, parallaxChanges = 0, lightPixels = 0;
        for (size_t p = 0; p < both.size(); p += 4) {
            const bool left = (p / 4) % w < static_cast<size_t>(w / 2);
            const bool normalChanged = !std::equal(&both[p], &both[p] + 3, &parallaxOnly[p]);
            const bool parallaxChanged = !std::equal(&parallaxOnly[p], &parallaxOnly[p] + 3, &neither[p]);
            if ((!left && normalChanged) || (left && parallaxChanged))
                throw std::runtime_error("Surface mapping toggle changed the other material");
            normalChanges += normalChanged;
            parallaxChanges += parallaxChanged;
            if ((p / 4) / w >= static_cast<size_t>(h * 4 / 5) &&
                both[p] == 255 && both[p + 1] == 255 && both[p + 2] == 255)
                ++lightPixels;
        }
        if (lightPixels < 20) throw std::runtime_error("Surface mapping light marker not visible");
        if (normalChanges < 100 || parallaxChanges < 100 || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Surface mapping toggles did not render distinct results");
        glUseProgram(0);
        std::cout << "PASS independent normal and parallax mapping toggles\n";
    }
    {
        auto scene = createHdrScene(root);
        const int w = std::min(640, width), h = std::min(360, height);
        auto capture = [&] {
            std::vector<unsigned char> image(w * h * 4);
            glViewport(0, 0, w, h);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            scene->render({1.f, 0.f, float(w) / h});
            glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, image.data());
            return image;
        };
        const auto mapped = capture();
        toggleCheckbox(*scene);
        const auto unmapped = capture();
        // 关闭色调映射后，原先保留亮度层次的高光通道应被截断。
        size_t compressedHighlights = 0;
        for (size_t p = 0; p < mapped.size(); p += 4) {
            for (int c = 0; c < 3; ++c) {
                if (unmapped[p + c] == 255 && mapped[p + c] >= 32 && mapped[p + c] <= 250) {
                    ++compressedHighlights;
                    break;
                }
            }
        }
        if (glGetError() != GL_NO_ERROR) throw std::runtime_error("OpenGL error in HDR tone mapping test");
        if (compressedHighlights < static_cast<size_t>(std::max(1, w * h / 10000)))
            throw std::runtime_error("HDR tone mapping did not compress clipped highlights");
        glUseProgram(0);
        std::cout << "PASS HDR tone mapping toggle and highlight compression\n";
    }
    {
        auto scene = createBloomScene(root);
        const int w = std::min(640, width), h = std::min(360, height);
        auto capture = [&] {
            std::vector<unsigned char> image(w * h * 4);
            glViewport(0, 0, w, h);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            scene->render({1.f, 0.f, float(w) / h});
            GLint draw = 0, read = 0, viewport[4];
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
            glGetIntegerv(GL_VIEWPORT, viewport);
            if (draw != 0 || read != 0 || viewport[0] != 0 || viewport[1] != 0 ||
                viewport[2] != w || viewport[3] != h)
                throw std::runtime_error("Bloom scene did not restore target/viewport");
            glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, image.data());
            return image;
        };
        const auto bloomed = capture();
        toggleCheckbox(*scene); // 关闭 Bloom
        const auto plain = capture();
        toggleCheckbox(*scene); // 重新开启，验证多遍管线可以重复执行。
        const auto restored = capture();
        // 关闭泛光后只有光源本身发亮；开启时周围原本较暗的像素应被光晕抬亮。
        size_t brightened = 0, divergent = 0;
        for (size_t p = 0; p < bloomed.size(); p += 4) {
            bool brighter = false;
            for (int c = 0; c < 3; ++c) brighter |= bloomed[p + c] > plain[p + c] + 8;
            if (brighter) ++brightened;
            if (!std::equal(&bloomed[p], &bloomed[p] + 3, &restored[p])) ++divergent;
        }
        if (glGetError() != GL_NO_ERROR) throw std::runtime_error("OpenGL error in bloom test");
        if (brightened < static_cast<size_t>(std::max(1, w * h / 500)))
            throw std::runtime_error("Bloom did not brighten pixels around bright lights");
        if (divergent != 0) throw std::runtime_error("Bloom toggle did not reproduce the same image");
        glUseProgram(0);
        std::cout << "PASS bloom glow, toggle and state restoration\n";
    }
    {
        auto scene = createPbrScene(root);
        const int w = std::min(640, width), h = std::min(360, height);
        auto capture = [&] {
            std::vector<unsigned char> image(w * h * 4);
            glViewport(0, 0, w, h);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            scene->render({1.f, 0.f, float(w) / h});
            glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, image.data());
            return image;
        };
        const auto textured = capture();
        toggleCheckbox(*scene, 1); // 关闭法线贴图，保留其余材质通道。
        const auto flat = capture();
        toggleCheckbox(*scene); // 切换到参数网格。
        const auto grid = capture();
        size_t normalChanges = 0, gridChanges = 0, gridCoverage = 0;
        for (size_t p = 0; p < textured.size(); p += 4) {
            int normalDelta = 0, gridDelta = 0;
            for (int c = 0; c < 3; ++c) {
                normalDelta += std::abs(int(textured[p + c]) - flat[p + c]);
                gridDelta += std::abs(int(flat[p + c]) - grid[p + c]);
            }
            if (normalDelta > 12) ++normalChanges;
            if (gridDelta > 12) ++gridChanges;
            if (grid[p] || grid[p + 1] || grid[p + 2]) ++gridCoverage;
        }
        if (glGetError() != GL_NO_ERROR) throw std::runtime_error("OpenGL error in PBR test");
        if (normalChanges < static_cast<size_t>(std::max(1, w * h / 1000)))
            throw std::runtime_error("PBR normal mapping did not change the material previews");
        const auto minGridPixels = static_cast<size_t>(std::max(1, w * h / 100));
        if (gridChanges < minGridPixels || gridCoverage < minGridPixels)
            throw std::runtime_error("PBR parameter grid is missing or unchanged");
        std::cout << "PASS PBR textured materials, normal mapping and parameter grid\n";
    }
    {
        auto scene = createShadowScene(root);
        const int x = width > 3 ? 3 : 0, y = height > 5 ? 5 : 0;
        const int w = std::min(640, width - x), h = std::min(360, height - y);
        auto capture = [&](float dt) {
            std::vector<unsigned char> image(w*h*4);
            glViewport(x, y, w, h);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            scene->render({1.f + dt, dt, float(w) / h});
            GLint draw, read, viewport[4];
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
            glGetIntegerv(GL_VIEWPORT, viewport);
            if (draw != 0 || read != 0 || viewport[0] != x || viewport[1] != y || viewport[2] != w || viewport[3] != h)
                throw std::runtime_error("Shadow scene did not restore target/viewport");
            glReadPixels(x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, image.data());
            return image;
        };
        auto shadowed = capture(0);
        toggleCheckbox(*scene);
        auto unshadowed = capture(0);
        auto waving = capture(.7f);
        size_t darkened = 0, moved = 0;
        for (size_t p = 0; p < shadowed.size(); p += 4) {
            if (int(unshadowed[p]) - int(shadowed[p]) > 8) ++darkened;
            if (std::abs(int(waving[p]) - int(unshadowed[p])) > 8) ++moved;
        }
        glUseProgram(0);
        if (darkened < 100 || moved < 100 || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Lulu scene lacks cast shadows or visible bone motion");
        std::cout << "PASS Lulu scene shadow toggle and bone motion\n";

        // 隐藏灯具，只测聚光灯对物体的照明；分别扣除其他三盏灯的贡献。
        toggleCheckbox(*scene, 1); // Show light markers
        const auto spotLit = capture(0);
        toggleCheckbox(*scene, 4); // Spotlight > Enabled（标题在第 3 行，从 0 起）
        const auto noSpotLit = capture(0);
        toggleCheckbox(*scene); // Cast shadows
        const auto noSpotShadow = capture(0);
        toggleCheckbox(*scene, 4); // 重新启用聚光灯，必须重新生成它的深度图。
        const auto spotShadow = capture(0);
        auto linearBlue = [](unsigned char value) { return std::pow(value / 255.f, 2.2f); };
        size_t spotPixels = 0, blockedPixels = 0;
        for (size_t p = 2; p < spotLit.size(); p += 4) {
            const float lit = linearBlue(spotLit[p]) - linearBlue(noSpotLit[p]);
            const float shadow = linearBlue(spotShadow[p]) - linearBlue(noSpotShadow[p]);
            if (lit > .025f) ++spotPixels;
            if (lit - shadow > .025f) ++blockedPixels;
        }
        glUseProgram(0);
        if (spotPixels < 100 || blockedPixels < 100 || glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Spotlight does not independently light the scene and cast shadows");
        std::cout << "PASS spotlight illumination and shadow map\n";
    }
    // Exercise every post-process shader branch and attachment reallocation.
    std::vector<unsigned char> original(160*90*4), output(original.size());
    for (int effect=0; effect<7; ++effect) {
        auto scene=createFramebufferScene(root,effect);
        for (int size : {80,160}) {
            glViewport(0,0,size,size*9/16);
            scene->render({1.f,.016f,16.f/9.f});
            GLint draw=0,read=0,viewport[4];
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
            glGetIntegerv(GL_VIEWPORT,viewport);
            if (draw!=0 || read!=0 || viewport[2]!=size || viewport[3]!=size*9/16)
                throw std::runtime_error("Framebuffer scene did not restore target/viewport");
        }
        glReadPixels(0,0,160,90,GL_RGBA,GL_UNSIGNED_BYTE,output.data());
        if (effect==0) original=output;
        if (effect==1 || effect==2) {
            for (size_t p=0;p<output.size();p+=4) {
                if (effect==1) {
                    for (int c=0;c<3;++c)
                        if (std::abs(int(output[p+c])+int(original[p+c])-255)>2)
                            throw std::runtime_error("Framebuffer invert output incorrect");
                } else if (output[p]!=output[p+1] || output[p]!=output[p+2])
                    throw std::runtime_error("Framebuffer grayscale output incorrect");
            }
        }
        if (glGetError()!=GL_NO_ERROR) throw std::runtime_error("Framebuffer effect GL error");
        glUseProgram(0); glBindVertexArray(0);
        std::cout << "PASS framebuffer effect + resize: " << effect << '\n';
    }
    // Render all independent reflection/refraction combinations. A skybox-only
    // image would look non-empty too, so require each object's half to change.
    std::vector<unsigned char> reflected(160*90*4), mapped(reflected.size());
    glViewport(0,0,160,90);
    for (int cubeMode=0;cubeMode<2;++cubeMode) for (int sphereMode=0;sphereMode<2;++sphereMode) {
        auto scene=createCubemapScene(root,cubeMode,sphereMode);
        glDepthMask(GL_TRUE); glClearDepth(1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        scene->render({1.f,.016f,16.f/9.f});
        glReadPixels(0,0,160,90,GL_RGBA,GL_UNSIGNED_BYTE,mapped.data());
        if (cubeMode==0 && sphereMode==0) reflected=mapped;
        size_t leftChanged=0,rightChanged=0;
        for (int y=0;y<90;++y) for (int x=0;x<160;++x) {
            size_t p=(y*160+x)*4;
            int difference=0;
            for (int c=0;c<3;++c) difference+=std::abs(int(mapped[p+c])-int(reflected[p+c]));
            if (difference>12) { if(x<80) ++leftChanged; else ++rightChanged; }
        }
        if ((cubeMode==1 && leftChanged<20) || (sphereMode==1 && rightChanged<20))
            throw std::runtime_error("Cubemap object reflection/refraction did not change");
        if (glGetError()!=GL_NO_ERROR) throw std::runtime_error("Cubemap GL error");
        glUseProgram(0); glBindVertexArray(0);
        std::cout << "PASS cubemap modes: " << cubeMode << ", " << sphereMode << '\n';
    }
    // 不仅检查行星非空：0 实例作为基线，实例化必须确实画出小行星，且与普通绘制一致。
    glViewport(0,0,320,180);
    std::vector<unsigned char> planetOnly(320*180*4),instancedPixels(planetOnly.size()),ordinary(planetOnly.size());
    // 天空盒覆盖整屏，因此"行星基线"的每个像素都应该被星空而非黑色背景占据。
    std::vector<unsigned char> skyOnly(planetOnly.size());
    for (int amount : {0,1,2000}) {
        for (bool instanced : {true,false}) {
            auto scene=createAsteroidBeltScene(root,amount,instanced);
            glClearColor(0,0,0,1); glDepthMask(GL_TRUE); glClearDepth(1);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            // 检查场景恢复自己修改的深度、混合、剔除和写掩码状态。
            glDisable(GL_DEPTH_TEST); glEnable(GL_BLEND); glEnable(GL_CULL_FACE); glDepthMask(GL_FALSE);
            // 小行星带回到独立场景后，机位与碎石尺寸都按 320x180 可辨认的尺度设置，
            // 不需要额外的调试放大，直接渲染即可。
            scene->render({1.f,.016f,16.f/9.f});
            GLboolean mask=GL_TRUE; glGetBooleanv(GL_DEPTH_WRITEMASK,&mask);
            if (glIsEnabled(GL_DEPTH_TEST) || !glIsEnabled(GL_BLEND) || !glIsEnabled(GL_CULL_FACE) || mask)
                throw std::runtime_error("Asteroid belt did not restore render state");
            auto& image=instanced ? instancedPixels : ordinary;
            glReadPixels(0,0,320,180,GL_RGBA,GL_UNSIGNED_BYTE,image.data());
            if (amount==0 && instanced) { planetOnly=image; skyOnly=image; }

            if (glGetError()!=GL_NO_ERROR) throw std::runtime_error("Asteroid belt GL error");
        }
        size_t changed=0,mismatch=0;
        for (size_t p=0;p<ordinary.size();p+=4) {
            int difference=0,error=0;
            for (int c=0;c<3;++c) {
                difference+=std::abs(int(instancedPixels[p+c])-int(planetOnly[p+c]));
                error+=std::abs(int(instancedPixels[p+c])-int(ordinary[p+c]));
            }
            if (difference>12) ++changed;
            if (error>6) ++mismatch;
        }
        // 太阳系场景下，实例化与普通绘制这两条路径共享同一批 model 矩阵，
        // 因此像素级结果必须一致：changed 表示"与无小行星基线相比是否有变化"，
        // mismatch 表示"两条路径之间是否有差异"。前者要大于阈值，后者要接近 0。
        if ((amount==2000 && changed<100) || mismatch>10)
            throw std::runtime_error("Asteroid belt instances missing or different from ordinary drawing");
        std::cout << "PASS asteroid belt instanced vs ordinary: " << amount << '\n';
    }
    // 星空背景：宇宙素材绝大部分是深色，不能用"非黑像素比例"判断，那样的阈值对
    // 《星际穿越》风格的黑洞全景毫无意义。改为与清屏色 (0,0,0) 对比平均亮度：
    // 没有天空盒时整屏接近 0；加载成功后视野内应有可见的星云与星点。
    // 同时统计最亮像素，确认确实存在亮星而不是一片死黑。
    size_t total=skyOnly.size()/4,litPixels=0,brightPixels=0;
    double sum=0.0;
    for (size_t p=0;p<skyOnly.size();p+=4) {
        const int value=std::max({skyOnly[p],skyOnly[p+1],skyOnly[p+2]});
        sum+=value;
        if (value>8) ++litPixels;
        if (value>80) ++brightPixels;
    }
    const double mean=sum/total;
    if (mean<3.0 || litPixels<total/5 || brightPixels<20)
        throw std::runtime_error("Asteroid belt skybox is missing or too dark");
    std::cout << "PASS asteroid belt skybox: mean " << mean << ", lit " << litPixels*100/total
              << "%, bright " << brightPixels << '\n';
    // Compare the same high-contrast silhouette with every anti-aliasing path.
    std::vector<unsigned char> noAA(160*90*4),aa(noAA.size());
    for(int mode=0;mode<4;++mode) {
        auto scene=createAntiAliasingScene(root,mode);
        for(int w : {128,160}) {
            glViewport(0,0,w,w*9/16);
            scene->render({1.f,.016f,16.f/9.f});
            GLint draw=0,read=0,vp[4];
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read); glGetIntegerv(GL_VIEWPORT,vp);
            if(draw || read || vp[2]!=w || vp[3]!=w*9/16)
                throw std::runtime_error("Anti-aliasing scene leaked framebuffer or viewport");
        }
        glReadPixels(0,0,160,90,GL_RGBA,GL_UNSIGNED_BYTE,aa.data());
        if(mode==0) {
            noAA=aa;
            size_t visible[5]={};
            for(size_t p=0;p<aa.size();p+=4) {
                float r=aa[p],g=aa[p+1],b=aa[p+2];
                if(g<45) continue;
                if(g>r*2 && g>b*1.3f) ++visible[0]; // cube
                if(b>g*1.3f && g>r*2) ++visible[1]; // sphere
                if(r>g*1.4f && g>b*2) ++visible[2]; // torus
                if(r>g*2 && b>g*2) ++visible[3]; // pyramid
                if(r>90 && std::abs(r-g)<3 && b<g*.9f) ++visible[4]; // bars
            }
            for(auto count : visible) if(count<5)
                throw std::runtime_error("Anti-aliasing geometry group missing");
        }
        else {
            size_t different=0;
            for(int y=0;y<90;++y) for(int x=80;x<160;++x) {
                size_t p=(y*160+x)*4;
                if(std::abs(int(aa[p+1])-int(noAA[p+1]))>2) ++different;
            }
            if(different<10) throw std::runtime_error("Anti-aliasing output did not affect edges");
        }
        if(glGetError()!=GL_NO_ERROR) throw std::runtime_error("Anti-aliasing GL error");
        glUseProgram(0); glBindVertexArray(0);
        std::cout << "PASS anti-aliasing algorithm + resize: " << mode << '\n';
    }
    // Each comparison pane must reproduce the corresponding standalone lighting model.
    std::vector<unsigned char> lighting[3];
    for(int mode=0;mode<3;++mode) {
        const int w=mode==2 ? 320 : 160;
        auto scene=createAdvancedLightingScene(root,mode);
        glViewport(0,0,w,180); glDepthMask(GL_TRUE); glClearColor(0,0,0,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        scene->render({1.f,.016f,float(w)/180});
        lighting[mode].resize(w*180*4);
        glReadPixels(0,0,w,180,GL_RGBA,GL_UNSIGNED_BYTE,lighting[mode].data());
        GLint vp[4]; glGetIntegerv(GL_VIEWPORT,vp);
        if(vp[0]!=0 || vp[1]!=0 || vp[2]!=w || vp[3]!=180 || glGetError()!=GL_NO_ERROR)
            throw std::runtime_error("Advanced lighting leaked viewport or GL error");
        glUseProgram(0); glBindVertexArray(0);
    }
    size_t lightingDifference=0,woodPixels=0;
    for(int y=0;y<180;++y) for(int x=0;x<160;++x) {
        size_t p=(y*160+x)*4;
        if(std::abs(int(lighting[0][p])-int(lighting[1][p]))>2) ++lightingDifference;
        if(lighting[0][p]>lighting[0][p+2]+5) ++woodPixels;
        for(int side=0;side<2;++side) for(int c=0;c<3;++c) {
            size_t q=(y*320+side*160+x)*4+c;
            if(std::abs(int(lighting[2][q])-int(lighting[side][p+c]))>1)
                throw std::runtime_error("Advanced lighting comparison views disagree");
        }
    }
    if(lightingDifference<50 || woodPixels<100)
        throw std::runtime_error("Advanced lighting lacks wood texture or distinct highlights");
    std::cout << "PASS Phong / Blinn-Phong lighting comparison\n";
    // Gamma panes must match standalone views, and enabling framebuffer sRGB
    // externally must not double-encode the manually corrected output.
    std::vector<unsigned char> gammaViews[4];
    for(int mode=0;mode<4;++mode) {
        auto scene=createGammaCorrectionScene(root,mode);
        int w=mode==2 ? 320 : 160;
        glViewport(0,0,w,180); glDepthMask(GL_TRUE); glClearColor(0,0,0,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glEnable(GL_FRAMEBUFFER_SRGB);
        scene->render({1.f,.016f,float(w)/180});
        GLint vp[4]; glGetIntegerv(GL_VIEWPORT,vp);
        if(!glIsEnabled(GL_FRAMEBUFFER_SRGB) || vp[0]!=0 || vp[1]!=0 || vp[2]!=w || vp[3]!=180)
            throw std::runtime_error("Gamma correction leaked viewport or sRGB state");
        glDisable(GL_FRAMEBUFFER_SRGB);
        gammaViews[mode].resize(w*180*4);
        glReadPixels(0,0,w,180,GL_RGBA,GL_UNSIGNED_BYTE,gammaViews[mode].data());
        if(glGetError()!=GL_NO_ERROR) throw std::runtime_error("Gamma correction GL error");
        glUseProgram(0); glBindVertexArray(0);
    }
    size_t gammaDifference=0,missingDecodeBrighter=0;
    for(int y=0;y<180;++y) for(int x=0;x<160;++x) {
        size_t p=(y*160+x)*4;
        if(std::abs(int(gammaViews[0][p])-int(gammaViews[1][p]))>3) ++gammaDifference;
        if(gammaViews[3][p]>gammaViews[1][p]+5) ++missingDecodeBrighter;
        for(int side=0;side<2;++side) for(int c=0;c<3;++c) {
            size_t q=(y*320+side*160+x)*4+c;
            if(std::abs(int(gammaViews[2][q])-int(gammaViews[side][p+c]))>1)
                throw std::runtime_error("Gamma comparison pane differs from standalone view");
        }
    }
    if(gammaDifference<100 || missingDecodeBrighter<100)
        throw std::runtime_error("Gamma correction or sRGB texture decoding has no visible effect");
    std::cout << "PASS gamma correction, sRGB decoding and comparison\n";
    // A skinned triangle must move with its bone; static import remains fixed.
    for(bool animated : {false,true}) {
        ModelViewOptions options; options.skeletalAnimation=animated;
        auto scene=createModelScene(root,root+"/resources/models/animated-triangle/triangle.gltf",options);
        std::vector<unsigned char> first(160*90*4),second(first.size());
        glViewport(0,0,160,90); glDepthMask(GL_TRUE); glClearColor(0,0,0,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        scene->render({0,0,16.f/9.f});
        glReadPixels(0,0,160,90,GL_RGBA,GL_UNSIGNED_BYTE,first.data());
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        scene->render({.5f,.5f,16.f/9.f});
        glReadPixels(0,0,160,90,GL_RGBA,GL_UNSIGNED_BYTE,second.data());
        size_t changed=0,visible=0;
        for(size_t p=0;p<first.size();p+=4) {
            if(first[p]) ++visible;
            if(first[p]!=second[p]) ++changed;
        }
        if(!visible || (animated ? changed<50 : changed!=0) || glGetError()!=GL_NO_ERROR)
            throw std::runtime_error("Skeletal animation/static model regression");
        glUseProgram(0); glBindVertexArray(0);
    }
    std::cout << "PASS skeletal animation loading and bone motion\n";
    {
        auto scene=createModelScene(root,root+"/resources/models/animated-triangle/triangle.gltf");
        auto capture=[&](float dt) {
            glViewport(0,0,160,90); glDepthMask(GL_TRUE); glClearColor(0,0,0,1);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            scene->render({.5f,dt,16.f/9.f});
            std::vector<unsigned char> pixels(160*90*4);
            glReadPixels(0,0,160,90,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            return pixels;
        };
        const auto original=capture(0);
        toggleCheckbox(*scene);
        const auto animated=capture(.5f);
        size_t changed=0;
        for(size_t p=0;p<original.size();p+=4) if(original[p]!=animated[p]) ++changed;
        if(changed<50) throw std::runtime_error("Enabling skeletal animation after loading has no effect");
        toggleCheckbox(*scene);
        if(capture(.5f)!=original) throw std::runtime_error("Disabling skeletal animation did not restore static model");
        if(glGetError()!=GL_NO_ERROR) throw std::runtime_error("Animation mode toggle GL error");
        glUseProgram(0); glBindVertexArray(0);
    }
    std::cout << "PASS animation toggle on already loaded model\n";

    // Geometry inspection must work even when the imported model has a texture.
    size_t solidPixels=0;
    for(int display=0;display<3;++display) {
        ModelViewOptions options;
        options.textures=false; options.flatShading=true;
        options.display=static_cast<ModelViewOptions::Display>(display);
        auto scene=createModelScene(root,root+"/resources/models/textured-quad/quad.obj",options);
        glViewport(0,0,160,90); glDepthMask(GL_TRUE); glClearColor(0,0,0,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        scene->render({1.f,.016f,16.f/9.f});
        std::vector<unsigned char> surface(160*90*4);
        glReadPixels(0,0,160,90,GL_RGBA,GL_UNSIGNED_BYTE,surface.data());
        size_t visible=0;
        for(size_t p=0;p<surface.size();p+=4) {
            if(surface[p] || surface[p+1] || surface[p+2]) ++visible;
            if(surface[p]!=surface[p+1] || surface[p]!=surface[p+2])
                throw std::runtime_error("Texture-free model surface is not neutral");
        }
        if(!visible) throw std::runtime_error("Model inspection mode is empty");
        if(display==0) solidPixels=visible;
        if(display==2 && visible>=solidPixels)
            throw std::runtime_error("Wireframe unexpectedly fills the model surface");
        GLint polygon[2]; glGetIntegerv(GL_POLYGON_MODE,polygon);
        if(polygon[0]!=GL_FILL || polygon[1]!=GL_FILL || glGetError()!=GL_NO_ERROR)
            throw std::runtime_error("Model inspection leaked polygon state or GL error");
        glUseProgram(0); glBindVertexArray(0);
        std::cout << "PASS texture-free model inspection: " << display << '\n';
    }
    // A cube has interpolated corner normals; a quad has a constant normal.
    // Their aligned front planes must shade identically in flat mode, even close up.
    std::vector<unsigned char> closePlane(640*360*4);
    for(int shape=0;shape<2;++shape) {
        ModelViewOptions options; options.textures=false; options.flatShading=true;
        auto scene=createModelScene(root,root+(shape==0 ? "/resources/models/textured-quad/quad.obj" : "/resources/models/cube/cube.obj"),options);
        SceneInput input; input.forward=true;
        scene->input(input,(4.5f-(shape==0 ? .2f : 1.2f))/2.5f);
        glViewport(0,0,640,360); glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        scene->render({1.f,.016f,16.f/9.f});
        std::vector<unsigned char> closeSurface(closePlane.size());
        glReadPixels(0,0,640,360,GL_RGBA,GL_UNSIGNED_BYTE,closeSurface.data());
        if(shape==0) closePlane=closeSurface;
        else {
            for(int y : {90,180,270}) for(int x : {160,320,480}) {
                size_t p=(y*640+x)*4;
                if(std::abs(int(closeSurface[p])-int(closePlane[p]))>2)
                    throw std::runtime_error("Flat model shading reverted to smooth when close up");
            }
        }
        glUseProgram(0); glBindVertexArray(0);
    }
    std::cout << "PASS close-up flat triangle shading\n";
    glDepthMask(GL_TRUE); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
    glViewport(0,0,width,height);

}
