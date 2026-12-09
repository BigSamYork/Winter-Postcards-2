// Rev01 Procedural Geometry Generator - Simplified
#include "geometry.hpp"
#include <GLFW/glfw3.h>
#include <glm/gtc/constants.hpp>
#include <cmath>

namespace Rev01 {

Mesh GeometryBuilder::createBearHead() {
    Mesh m;
    
    // Stylised bear head: sphere, slightly squashed, with big black nose
    int stacks = 12, slices = 24;
    float radius = 0.08f;
    
    // Create sphere vertices (white face)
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
            v.color = glm::vec3(1.0f);  // White
            m.vertices.push_back(v);
        }
    }
    
    // Simple indices (triangle fan per slice)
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
    
    // Stylised body: ovoid capsule, plump proportions (white)
    int stacks = 16, slices = 32;
    float radiusX = 0.12f, radiusY = 0.18f, radiusZ = 0.12f;
    
    for (int i = 0; i <= stacks; i++) {
        float phi = glm::pi<float>() * i / stacks;
        for (int j = 0; j <= slices; j++) {
            float theta = 2.0f * glm::pi<float>() * j / slices;
            
            float x = radiusX * std::sin(phi) * std::cos(theta);
            float y = radiusY * (std::cos(phi) - 0.5f);  // Slight offset
            float z = radiusZ * std::sin(phi) * std::sin(theta);
            
            Vertex v;
            v.pos = glm::vec3(x, y, z);
            v.normal = glm::normalize(glm::vec3(x / radiusX, y / radiusY, z / radiusZ));
            v.color = glm::vec3(0.95f, 0.95f, 1.0f);  // Off-white
            m.vertices.push_back(v);
        }
    }
    
    // Indices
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
    
    // Stylised limb: tapered cylinder (black)
    int segments = 8;
    float topRadius = 0.04f, bottomRadius = 0.03f, height = 0.15f;
    
    for (int i = 0; i <= segments; i++) {
        float t = static_cast<float>(i) / segments;
        float y = t * height;
        float r = topRadius + t * (bottomRadius - topRadius);
        
        for (int j = 0; j < 16; j++) {
            float theta = 2.0f * glm::pi<float>() * j / 16;
            float x = r * std::cos(theta);
            float z = r * std::sin(theta);
            
            Vertex v;
            v.pos = glm::vec3(x, y, z);
            v.normal = glm::normalize(glm::vec3(x, 0, z));
            v.color = glm::vec3(0.1f, 0.1f, 0.1f);  // Black
            m.vertices.push_back(v);
        }
    }
    
    // Indices: triangle strips
    for (int i = 0; i < segments; i++) {
        for (int j = 0; j < 16; j++) {
            uint32_t a = i * 16 + j;
            uint32_t b = a + 1 % 16;
            uint32_t c = a + 16;
            uint32_t d = c + 1 % 16;
            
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
    
    // Stylised skate: curved runner with exaggerated blade
    // Boot: simple box
    Vertex v;
    v.color = glm::vec3(0.5f, 0.5f, 0.6f);
    
    // Blade: curved arc
    int bladeSegments = 20;
    float bladeRadius = 0.08f;
    for (int i = 0; i <= bladeSegments; i++) {
        float t = static_cast<float>(i) / bladeSegments;
        float angle = glm::pi<float>() * 0.3f * t;
        
        float x = -bladeRadius * std::sin(angle);
        float z = bladeRadius * (1.0f - std::cos(angle));
        
        for (int w = -1; w <= 1; w++) {
            v.pos = glm::vec3(x, 0.01f * w, z);
            v.normal = glm::normalize(glm::vec3(0, 1, 0));
            m.vertices.push_back(v);
        }
    }
    
    return m;
}

Mesh GeometryBuilder::createGroundPlane(float width, float depth) {
    Mesh m;
    
    int xsegments = 20, zsegments = 20;
    float dx = width / xsegments, dz = depth / zsegments;
    
    for (int i = 0; i <= xsegments; i++) {
        for (int j = 0; j <= zsegments; j++) {
            Vertex v;
            v.pos = glm::vec3(-width/2 + i * dx, 0, -depth/2 + j * dz);
            v.normal = glm::vec3(0, 1, 0);
            v.color = glm::vec3(0.4f, 0.5f, 0.6f);  // Bluish-gray ice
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
