// Rev02 Procedural Geometry Generator - Realistic
#include "geometry.hpp"
#include <GLFW/glfw3.h>
#include <glm/gtc/constants.hpp>
#include <cmath>

namespace Rev02 {

Mesh GeometryBuilder::createBearHead() {
    Mesh m;
    
    // Realistic bear head: higher resolution sphere with proper facial structure
    int stacks = 24, slices = 48;
    float radius = 0.08f;
    
    // Create sphere vertices (brown/white fur)
    for (int i = 0; i <= stacks; i++) {
        float phi = glm::pi<float>() * i / stacks;
        for (int j = 0; j <= slices; j++) {
            float theta = 2.0f * glm::pi<float>() * j / slices;
            
            float x = radius * std::sin(phi) * std::cos(theta);
            float y = radius * std::cos(phi);
            float z = radius * std::sin(phi) * std::sin(theta);
            
            Vertex v;
            v.pos = glm::vec3(x, y, z);
            v.normal = glm::normalize(v.pos);
            
            // Face: white, back/top: brown
            if (z < 0) {
                v.color = glm::vec3(0.95f, 0.95f, 1.0f);  // White front face
            } else {
                v.color = glm::vec3(0.4f, 0.3f, 0.2f);    // Brown back
            }
            m.vertices.push_back(v);
        }
    }
    
    // Triangle strip indices
    for (int i = 0; i < stacks; i++) {
        for (int j = 0; j < slices; j++) {
            uint32_t a = i * (slices + 1) + j;
            uint32_t b = a + 1;
            uint32_t c = a + slices + 1;
            uint32_t d = c + 1;
            
            m.indices.push_back(a);
            m.indices.push_back(c);
            m.indices.push_back(b);
            
            m.indices.push_back(b);
            m.indices.push_back(c);
            m.indices.push_back(d);
        }
    }
    
    return m;
}

Mesh GeometryBuilder::createBearBody() {
    Mesh m;
    
    // Realistic body: proper bear proportions (wider, more natural)
    int stacks = 20, slices = 40;
    float radiusX = 0.14f, radiusY = 0.16f, radiusZ = 0.14f;
    
    for (int i = 0; i <= stacks; i++) {
        float phi = glm::pi<float>() * i / stacks;
        for (int j = 0; j <= slices; j++) {
            float theta = 2.0f * glm::pi<float>() * j / slices;
            
            float x = radiusX * std::sin(phi) * std::cos(theta);
            float y = radiusY * (std::cos(phi) - 0.3f);
            float z = radiusZ * std::sin(phi) * std::sin(theta);
            
            Vertex v;
            v.pos = glm::vec3(x, y, z);
            v.normal = glm::normalize(glm::vec3(x / radiusX, y / radiusY, z / radiusZ));
            
            // Brown fur with slight variation
            float variation = 0.1f * (std::sin(theta * 3) + std::sin(phi * 2)) * 0.5f;
            v.color = glm::vec3(0.35f + variation, 0.25f + variation, 0.15f + variation);
            m.vertices.push_back(v);
        }
    }
    
    for (int i = 0; i < stacks; i++) {
        for (int j = 0; j < slices; j++) {
            uint32_t a = i * (slices + 1) + j;
            uint32_t b = a + 1;
            uint32_t c = a + slices + 1;
            uint32_t d = c + 1;
            
            m.indices.push_back(a);
            m.indices.push_back(c);
            m.indices.push_back(b);
            
            m.indices.push_back(b);
            m.indices.push_back(c);
            m.indices.push_back(d);
        }
    }
    
    return m;
}

Mesh GeometryBuilder::createBearLimb() {
    Mesh m;
    
    // Realistic limb: proper bone structure, natural tapering
    int segments = 12;
    float topRadius = 0.035f, bottomRadius = 0.025f, height = 0.15f;
    
    for (int i = 0; i <= segments; i++) {
        float t = static_cast<float>(i) / segments;
        float y = t * height;
        float r = topRadius + t * (bottomRadius - topRadius);
        
        for (int j = 0; j < 32; j++) {  // Higher resolution
            float theta = 2.0f * glm::pi<float>() * j / 32;
            float x = r * std::cos(theta);
            float z = r * std::sin(theta);
            
            Vertex v;
            v.pos = glm::vec3(x, y, z);
            v.normal = glm::normalize(glm::vec3(x, 0, z));
            
            // Brown with slight variation
            float var = 0.05f * std::sin(theta * 4);
            v.color = glm::vec3(0.35f + var, 0.25f + var, 0.15f + var);
            m.vertices.push_back(v);
        }
    }
    
    for (int i = 0; i < segments; i++) {
        for (int j = 0; j < 32; j++) {
            uint32_t a = i * 32 + j;
            uint32_t b = i * 32 + (j + 1) % 32;
            uint32_t c = a + 32;
            uint32_t d = b + 32;
            
            m.indices.push_back(a);
            m.indices.push_back(c);
            m.indices.push_back(b);
            
            m.indices.push_back(b);
            m.indices.push_back(c);
            m.indices.push_back(d);
        }
    }
    
    return m;
}

Mesh GeometryBuilder::createSkate() {
    Mesh m;
    
    // Realistic skate: hockey-style boot with true blade curve
    // Boot part
    int bootSegs = 8;
    for (int i = 0; i <= bootSegs; i++) {
        float t = static_cast<float>(i) / bootSegs;
        float y = 0.02f - t * 0.02f;
        
        for (int j = 0; j < 16; j++) {
            float theta = 2.0f * glm::pi<float>() * j / 16;
            float x = 0.03f * std::cos(theta);
            float z = 0.04f * std::sin(theta);
            
            Vertex v;
            v.pos = glm::vec3(x, y, z);
            v.normal = glm::normalize(glm::vec3(x, 0, z));
            v.color = glm::vec3(0.5f, 0.4f, 0.4f);  // Boot tan
            m.vertices.push_back(v);
        }
    }
    
    // Blade: realistic hockey curve
    int bladeSegs = 30;
    float bladeRadius = 0.06f;
    for (int i = 0; i <= bladeSegs; i++) {
        float t = static_cast<float>(i) / bladeSegs;
        float angle = glm::pi<float>() * 0.4f * t;
        
        float x = -bladeRadius * std::sin(angle);
        float z = bladeRadius * (1.0f - std::cos(angle));
        
        for (int w = -1; w <= 1; w++) {
            Vertex v;
            v.pos = glm::vec3(x, 0.001f * w - 0.015f, z);
            v.normal = glm::normalize(glm::vec3(0, w, 0));
            v.color = glm::vec3(0.3f, 0.3f, 0.3f);  // Dark steel blade
            m.vertices.push_back(v);
        }
    }
    
    return m;
}

Mesh GeometryBuilder::createGroundPlane(float width, float depth) {
    Mesh m;
    
    // Realistic ground: high tessellation, procedural snow features
    int xsegments = 40, zsegments = 40;
    float dx = width / xsegments, dz = depth / zsegments;
    
    for (int i = 0; i <= xsegments; i++) {
        for (int j = 0; j <= zsegments; j++) {
            float x = -width/2 + i * dx;
            float z = -depth/2 + j * dz;
            
            // Procedural height variation (subtle snow bumps)
            float height = 0.001f * (std::sin(x * 5) + std::cos(z * 5));
            
            Vertex v;
            v.pos = glm::vec3(x, height, z);
            v.normal = glm::vec3(0, 1, 0);
            
            // Realistic snow color with variation
            float var = 0.05f * (std::sin(x * 7) * std::cos(z * 7));
            v.color = glm::vec3(0.9f + var, 0.92f + var, 0.95f + var);  // Cool white snow
            m.vertices.push_back(v);
        }
    }
    
    for (int i = 0; i < xsegments; i++) {
        for (int j = 0; j < zsegments; j++) {
            uint32_t a = i * (zsegments + 1) + j;
            uint32_t b = a + 1;
            uint32_t c = a + zsegments + 1;
            uint32_t d = c + 1;
            
            m.indices.push_back(a);
            m.indices.push_back(c);
            m.indices.push_back(b);
            
            m.indices.push_back(b);
            m.indices.push_back(c);
            m.indices.push_back(d);
        }
    }
    
    return m;
}

}
