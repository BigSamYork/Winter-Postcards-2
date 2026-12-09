// Unified Renderer Implementation
#include "unified_renderer.hpp"
#include "show.hpp"
#include "../rev01-stylised/src/geometry.hpp"
#include "../rev02-miniature/src/geometry.hpp"
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>

UnifiedRenderer::UnifiedRenderer() {
    std::cout << "Initializing unified renderer...\n";
    
    try {
        // Create both renderers (lazy; will compile shaders when first used)
        rev01_ = std::make_unique<Rev01::Renderer>();
        rev02_ = std::make_unique<Rev02::Renderer>();
        
        // Default camera setup (1280x600, aspect 2.133:1)
        setProjection(1280, 600);
        
        std::cout << "Unified renderer initialized successfully\n";
    } catch (const std::exception& e) {
        std::cerr << "Failed to initialize renderer: " << e.what() << "\n";
        throw;
    }
}

UnifiedRenderer::~UnifiedRenderer() {
}

void UnifiedRenderer::setStyle(int style) {
    if (style != style_) {
        style_ = style;
        std::cout << "Switched to " << (style_ == 0 ? "Stylised (Rev01)" : "Miniature (Rev02)") << " style\n";
    }
}

void UnifiedRenderer::setProjection(int width, int height) {
    screenWidth_ = width;
    screenHeight_ = height;
    
    // Perspective camera: original game had 1280x600 @ horizon 165px
    // Field of view chosen to match horizon depth
    float aspect = float(width) / float(height);
    float fov = glm::radians(50.0f);  // Wide FOV for scenic view
    
    projectionMatrix_ = glm::perspective(fov, aspect, 0.01f, 1000.0f);
    
    // View matrix: eye elevated, looking into scene
    // Will be adjusted per-postcard in setupCameraForPostcard()
    viewMatrix_ = glm::mat4(1.0f);
}

void UnifiedRenderer::setupCameraForPostcard(int postcard) {
    // Camera position varies by postcard scene
    // For now: simple fixed camera looking at scene center
    
    // Eye position: elevated, looking slightly down
    glm::vec3 eye(0.0f, 1.5f, -3.0f);
    glm::vec3 center(0.0f, 0.5f, 1.0f);
    glm::vec3 up(0.0f, 1.0f, 0.0f);
    
    viewMatrix_ = glm::lookAt(eye, center, up);
}

void UnifiedRenderer::render(double elapsed, double fadePhase) {
    // Determine which postcard is currently playing
    // (This would come from the Player state; for now, hardcode postcard 0)
    int currentPostcard = 0;  // TODO: Get from Show::Player
    
    // Setup camera for this postcard
    setupCameraForPostcard(currentPostcard);
    
    // Clear buffers
    glClearColor(0.1f, 0.15f, 0.2f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    // Enable depth testing
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    
    // Render based on selected style
    if (style_ == 0) {
        // Stylised (Rev01)
        if (rev01_) {
            rev01_->render(elapsed, fadePhase);
        }
    } else {
        // Miniature (Rev02)
        if (rev02_) {
            rev02_->render(elapsed, fadePhase);
        }
    }
    
    // Draw common elements (UI, fade overlay, etc.)
    drawCommonElements(elapsed, fadePhase);
    
    glDisable(GL_DEPTH_TEST);
}

void UnifiedRenderer::drawCommonElements(double elapsed, double fadePhase) {
    // Draw fade overlay
    if (fadePhase > 0.0 && fadePhase < 1.0) {
        // Simple alpha fade: fully transparent at start/end, opaque at 0.5
        float alpha = 1.0f - std::abs(fadePhase - 0.5f) * 2.0f;
        
        // TODO: Draw semi-transparent quad overlay
        // Color: black or white depending on fade direction
        
        if (fadePhase > 0.4f && fadePhase < 0.6f) {
            // Black frame at peak
            float blackOpacity = 1.0f - std::abs(fadePhase - 0.5f) * 10.0f;  // Narrow peak
            if (blackOpacity > 0.01f) {
                // Would draw black overlay quad here
            }
        }
    }
}
