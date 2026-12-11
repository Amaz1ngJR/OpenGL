#pragma once
#include <glad/glad.h>
#include <stdexcept>

namespace sceneSupport {
// FBO 只组织附件；普通场景用 RGB8，HDR 用 RGBA16F 保留超过 1 的线性亮度。
struct RenderTarget {
    GLuint fbo=0, color=0, depthStencil=0;
    int width=0, height=0;
    const GLenum colorFormat;
    explicit RenderTarget(GLenum format = GL_RGB8) : colorFormat(format) {
        glGenFramebuffers(1,&fbo); glGenTextures(1,&color);
        glGenRenderbuffers(1,&depthStencil);
    }
    ~RenderTarget() {
        glDeleteFramebuffers(1,&fbo); glDeleteTextures(1,&color);
        glDeleteRenderbuffers(1,&depthStencil);
    }
    RenderTarget(const RenderTarget&)=delete;
    RenderTarget& operator=(const RenderTarget&)=delete;
    void resize(int w,int h) {
        if (width==w && height==h) return;
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glBindTexture(GL_TEXTURE_2D,color);
        // nullptr 只分配存储，不上传图片；窗口尺寸变化后两个附件都要重新分配。
        glTexImage2D(GL_TEXTURE_2D,0,colorFormat,w,h,0,GL_RGBA,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,color,0);
        // 深度/模板不需要在后处理中采样，用 renderbuffer 即可；颜色则必须用纹理。
        glBindRenderbuffer(GL_RENDERBUFFER,depthStencil);
        glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,w,h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,depthStencil);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Incomplete off-screen framebuffer");
        width=w; height=h;
    }
};

// 即使附件分配失败，也要恢复调用方的帧缓冲、视口和写掩码。
struct RenderState {
    GLint drawFbo,readFbo,viewport[4],renderbuffer,activeTexture,texture0,depthFunc;
    GLboolean depth=glIsEnabled(GL_DEPTH_TEST),blend=glIsEnabled(GL_BLEND),
              cull=glIsEnabled(GL_CULL_FACE),stencil=glIsEnabled(GL_STENCIL_TEST),
              srgb=glIsEnabled(GL_FRAMEBUFFER_SRGB),scissor=glIsEnabled(GL_SCISSOR_TEST),depthMask;
    GLfloat clearColor[4]; GLdouble clearDepth;
    RenderState() {
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&drawFbo);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&readFbo);
        glGetIntegerv(GL_VIEWPORT,viewport); glGetIntegerv(GL_RENDERBUFFER_BINDING,&renderbuffer);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&activeTexture); glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture0);
        glGetIntegerv(GL_DEPTH_FUNC,&depthFunc); glGetBooleanv(GL_DEPTH_WRITEMASK,&depthMask);
        glGetFloatv(GL_COLOR_CLEAR_VALUE,clearColor); glGetDoublev(GL_DEPTH_CLEAR_VALUE,&clearDepth);
    }
    ~RenderState() {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,drawFbo); glBindFramebuffer(GL_READ_FRAMEBUFFER,readFbo);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        glBindRenderbuffer(GL_RENDERBUFFER,renderbuffer);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,texture0); glActiveTexture(activeTexture);
        glDepthFunc(depthFunc); glDepthMask(depthMask);
        glClearColor(clearColor[0],clearColor[1],clearColor[2],clearColor[3]); glClearDepth(clearDepth);
        restore(GL_DEPTH_TEST,depth); restore(GL_BLEND,blend); restore(GL_CULL_FACE,cull);
        restore(GL_STENCIL_TEST,stencil); restore(GL_SCISSOR_TEST,scissor); restore(GL_FRAMEBUFFER_SRGB,srgb);
    }
    static void restore(GLenum cap,GLboolean enabled) { if (enabled) glEnable(cap); else glDisable(cap); }
};
} // namespace sceneSupport
