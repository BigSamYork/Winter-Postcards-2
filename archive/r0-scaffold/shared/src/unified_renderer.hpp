// Unified Renderer - Abstraction layer for both Rev01 and Rev02
// Handles style switching, common rendering logic

#pragma once
#include <glm/glm.hpp>
#include <memory>

namespace Rev01 { class Renderer; }
namespace Rev02 { class Renderer; }

class UnifiedRenderer {
public:
    UnifiedRenderer();
    ~UnifiedRenderer();
    
    // Switch between styles (0 = stylised, 1 = miniature)
    void setStyle(int style);
    int getStyle() const { return style_; }
    
    // Render current postcard
    // elapsed: time since start (seconds)
    // fadePhase: 0.0 (fully in) to 1.0 (fully out) during 3.2s fade
    void render(double elapsed, double fadePhase);
    
    // Set camera projection (once at startup)
    void setProjection(int width, int height);
    
private:
    int style_ = 0;  // 0 = Rev01, 1 = Rev02
    std::unique_ptr<Rev01::Renderer> rev01_;
    std::unique_ptr<Rev02::Renderer> rev02_;
    
    glm::mat4 projectionMatrix_;
    glm::mat4 viewMatrix_;
    int screenWidth_ = 1280, screenHeight_ = 600;
    
    void setupCameraForPostcard(int postcard);
    void drawCommonElements(double elapsed, double fadePhase);
};
