// Winter Postcards - Unified Playback
// Renders 41 postcards with stylised (Rev01) or miniature (Rev02) geometry.
// Press 'S' to toggle style, keyboard controls for playback.

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <cmath>
#include <cstring>

#include "../shared/render/show.hpp"
#include "../shared/motion/kinematics.hpp"
#include "unified_renderer.hpp"

class WinterPostcardsApp {
    GLFWwindow* window_ = nullptr;
    std::unique_ptr<Show::Player> player_;
    std::unique_ptr<UnifiedRenderer> renderer_;
    
    int style_ = 0;  // 0 = Rev01 (Stylised), 1 = Rev02 (Miniature)
    bool windowed_ = false;
    bool garage_ = false;
    int width_ = 1280, height_ = 600;
    
    double startTime_ = 0;
    
public:
    WinterPostcardsApp(bool windowed, bool garage) 
        : windowed_(windowed), garage_(garage) {
        
        if (garage_) {
            height_ = 800;  // 200 black rows above 600
        }
        
        if (!glfwInit()) {
            std::cerr << "GLFW initialization failed\n";
            exit(1);
        }
        
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
        
        const char* title = "Winter Postcards - Next Generation";
        GLFWmonitor* monitor = windowed_ ? nullptr : glfwGetPrimaryMonitor();
        
        window_ = glfwCreateWindow(width_, height_, title, monitor, nullptr);
        if (!window_) {
            std::cerr << "Window creation failed\n";
            glfwTerminate();
            exit(1);
        }
        
        glfwMakeContextCurrent(window_);
        glfwSwapInterval(1);  // VSync enabled
        
        glfwSetWindowUserPointer(window_, this);
        glfwSetKeyCallback(window_, keyCallback);
        
        // Initialize player with seed 2033 (match original)
        player_ = std::make_unique<Show::Player>(2033);
        
        // Initialize renderer
        renderer_ = std::make_unique<UnifiedRenderer>();
        renderer_->setProjection(width_, height_);
        
        std::cout << "Winter Postcards initialized\n";
        std::cout << "Resolution: " << width_ << "x" << height_ << "\n";
        std::cout << "Windowed: " << (windowed_ ? "YES" : "NO") << "\n";
        std::cout << "Garage mode: " << (garage_ ? "YES" : "NO") << "\n";
        std::cout << "\nKeyboard Controls:\n";
        std::cout << "  Space/Right: Fade to next postcard\n";
        std::cout << "  N: Cut to next postcard\n";
        std::cout << "  P: Pause/Resume\n";
        std::cout << "  A: Restore story timing\n";
        std::cout << "  1-9: Hold for N seconds\n";
        std::cout << "  S: Toggle Stylised ↔ Miniature\n";
        std::cout << "  G: Toggle garage mode (200px black rows)\n";
        std::cout << "  Esc: Exit\n";
        
        startTime_ = glfwGetTime();
    }
    
    ~WinterPostcardsApp() {
        renderer_.reset();
        player_.reset();
        if (window_) {
            glfwDestroyWindow(window_);
        }
        glfwTerminate();
    }
    
    void run() {
        while (!glfwWindowShouldClose(window_)) {
            double now = glfwGetTime();
            double elapsed = now - startTime_;
            
            // Update playback
            player_->frame(elapsed);
            
            // Render
            renderer_->render(elapsed, player_->fadePhase());
            
            // Handle garage mode
            if (garage_) {
                // Draw black rows top and bottom (projector framing)
                glDisable(GL_DEPTH_TEST);
                // TODO: Render black rectangles via overlay shader
            }
            
            glfwSwapBuffers(window_);
            glfwPollEvents();
        }
    }
    
    static void keyCallback(GLFWwindow* w, int key, int, int action, int) {
        if (action != GLFW_PRESS) return;
        
        WinterPostcardsApp* app = static_cast<WinterPostcardsApp*>(glfwGetWindowUserPointer(w));
        
        char c = '\0';
        switch (key) {
        case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(w, true); return;
        case GLFW_KEY_SPACE:
        case GLFW_KEY_RIGHT:  c = ' '; break;
        case GLFW_KEY_N:
        case GLFW_KEY_PAGE_DOWN: c = 'N'; break;
        case GLFW_KEY_P:      c = 'P'; break;
        case GLFW_KEY_A:      c = 'A'; break;
        case GLFW_KEY_B:      c = 'B'; break;
        case GLFW_KEY_Y:      c = 'Y'; break;
        case GLFW_KEY_G:      c = 'G'; break;
        case GLFW_KEY_S:      c = 'S'; break;
        case GLFW_KEY_0:
        case GLFW_KEY_KP_0:   c = '0'; break;
        case GLFW_KEY_1:
        case GLFW_KEY_KP_1:   c = '1'; break;
        case GLFW_KEY_2:
        case GLFW_KEY_KP_2:   c = '2'; break;
        case GLFW_KEY_3:
        case GLFW_KEY_KP_3:   c = '3'; break;
        case GLFW_KEY_4:
        case GLFW_KEY_KP_4:   c = '4'; break;
        case GLFW_KEY_5:
        case GLFW_KEY_KP_5:   c = '5'; break;
        case GLFW_KEY_6:
        case GLFW_KEY_KP_6:   c = '6'; break;
        case GLFW_KEY_7:
        case GLFW_KEY_KP_7:   c = '7'; break;
        case GLFW_KEY_8:
        case GLFW_KEY_KP_8:   c = '8'; break;
        case GLFW_KEY_9:
        case GLFW_KEY_KP_9:   c = '9'; break;
        default: return;
        }
        
        if (c == 'S') {
            app->style_ = 1 - app->style_;
            app->renderer_->setStyle(app->style_);
        } else if (c == 'G') {
            app->garage_ = !app->garage_;
            std::cout << "Garage mode: " << (app->garage_ ? "ON" : "OFF") << "\n";
        } else {
            app->player_->key(c);
        }
    }
};

int main(int argc, char** argv) {
    bool windowed = false, garage = false;
    
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "/w") == 0 || std::strcmp(argv[i], "--window") == 0) {
            windowed = true;
        } else if (std::strcmp(argv[i], "/garage") == 0 || std::strcmp(argv[i], "--garage") == 0) {
            garage = true;
        }
    }
    
    try {
        WinterPostcardsApp app(windowed, garage);
        app.run();
        std::cout << "Winter Postcards closed normally\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << "\n";
        return 1;
    }
}
