// Fade & Blend System
// 3.2-second crossfade between postcards with configurable blend mode

#pragma once
#include <glm/glm.hpp>
#include <cmath>

namespace Fade {

// Fade timing profile
enum EasingCurve : uint8_t {
    Linear = 0,
    EaseInQuad = 1,
    EaseOutQuad = 2,
    EaseInOutQuad = 3,
    SmoothStep = 4,  // Smooth as glass (Hermite)
};

// Fade phase state
struct FadeState {
    double elapsed = 0.0;      // Time since fade start (seconds)
    static constexpr double DURATION = 3.2;  // Total fade duration
    
    bool isActive() const { return elapsed < DURATION; }
    double progress() const { return elapsed / DURATION; }
    
    void tick(double delta) {
        if (elapsed < DURATION) {
            elapsed += delta;
        }
    }
    
    void reset() { elapsed = 0.0; }
};

// Compute fade easing curve
inline float easeValue(float t, EasingCurve curve) {
    // t: 0.0 to 1.0
    t = glm::clamp(t, 0.0f, 1.0f);
    
    switch (curve) {
    case Linear:
        return t;
    
    case EaseInQuad:
        return t * t;
    
    case EaseOutQuad:
        return 1.0f - (1.0f - t) * (1.0f - t);
    
    case EaseInOutQuad:
        if (t < 0.5f) {
            return 2.0f * t * t;
        } else {
            float u = 1.0f - 2.0f * (1.0f - t);
            return 1.0f - 2.0f * u * u;
        }
    
    case SmoothStep:
        // Hermite: 3t^2 - 2t^3
        return t * t * (3.0f - 2.0f * t);
    
    default:
        return t;
    }
}

// Crossfade sampler
struct Crossfade {
    FadeState fade;
    EasingCurve curve = SmoothStep;
    
    // Get blend factor for current scene
    // Returns: [0, 1] where 0 = fully old, 1 = fully new
    float blendFactor() const {
        if (!fade.isActive()) {
            return 1.0f;  // Fully new scene
        }
        
        float progress = fade.progress();
        
        // Fade out old scene (0 to 0.5)
        // Black frame (0.5)
        // Fade in new scene (0.5 to 1.0)
        
        if (progress < 0.5f) {
            // Fading out old scene
            float t = progress * 2.0f;  // 0 to 1 over first half
            return -easeValue(t, curve) + 1.0f;  // 1 to 0
        } else {
            // Fading in new scene
            float t = (progress - 0.5f) * 2.0f;  // 0 to 1 over second half
            return easeValue(t, curve);  // 0 to 1
        }
    }
    
    // Get opacity for black frame (peak at 0.5)
    float blackFrameOpacity() const {
        if (!fade.isActive()) {
            return 0.0f;
        }
        
        float progress = fade.progress();
        
        // Black frame peaks at 0.5, width ~0.1 (centered)
        float center = 0.5f;
        float halfWidth = 0.05f;
        float dist = std::abs(progress - center);
        
        if (dist < halfWidth) {
            // Gaussian-like peak
            float normalized = dist / halfWidth;
            return 1.0f - normalized * normalized;
        }
        return 0.0f;
    }
    
    // Tick and update fade state
    void tick(double delta) {
        fade.tick(delta);
    }
    
    // Start a new fade
    void start(EasingCurve c = SmoothStep) {
        fade.reset();
        curve = c;
    }
};

// Time-parameterized blend between two values
template<typename T>
inline T blend(T oldValue, T newValue, float factor) {
    return oldValue * (1.0f - factor) + newValue * factor;
}

// Specialized for glm::vec3
inline glm::vec3 blend(glm::vec3 oldValue, glm::vec3 newValue, float factor) {
    return glm::mix(oldValue, newValue, factor);
}

// Specialized for glm::quat
inline glm::quat blend(glm::quat oldValue, glm::quat newValue, float factor) {
    return glm::slerp(oldValue, newValue, factor);
}

}  // namespace Fade

#endif
