// Rev01 Stylised Geometry - KungFu Panda style
// Exaggerated proportions, bold silhouettes, painterly colors

#pragma once
#include <glm/glm.hpp>
#include <vector>
#include <cstdint>
#include <cmath>

namespace Rev01 {

struct Vertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec3 color;
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    uint32_t vao = 0, vbo = 0, ebo = 0;
};

class GeometryBuilder {
public:
    // Helper: Create UV sphere with exaggeration
    static Mesh createSphere(float radius, int slices, int stacks, 
                            glm::vec3 color, float squashFactor = 1.0f) {
        Mesh m;
        
        for (int i = 0; i <= stacks; i++) {
            float phi = glm::pi<float>() * i / stacks;
            float sinPhi = std::sin(phi);
            float cosPhi = std::cos(phi);
            
            for (int j = 0; j <= slices; j++) {
                float theta = 2.0f * glm::pi<float>() * j / slices;
                float sinTheta = std::sin(theta);
                float cosTheta = std::cos(theta);
                
                float x = radius * sinPhi * cosTheta;
                float y = radius * cosPhi * squashFactor;
                float z = radius * sinPhi * sinTheta;
                
                Vertex v;
                v.pos = glm::vec3(x, y, z);
                v.normal = glm::normalize(v.pos);
                v.color = color;
                
                m.vertices.push_back(v);
            }
        }
        
        // Build indices for triangle strips
        for (int i = 0; i < stacks; i++) {
            for (int j = 0; j < slices; j++) {
                int first = i * (slices + 1) + j;
                int second = first + slices + 1;
                
                m.indices.push_back(first);
                m.indices.push_back(second);
                m.indices.push_back(first + 1);
                
                m.indices.push_back(first + 1);
                m.indices.push_back(second);
                m.indices.push_back(second + 1);
            }
        }
        
        return m;
    }
    
    // Helper: Create tapered cylinder
    static Mesh createTaperedCylinder(float topRadius, float bottomRadius, 
                                      float height, int segments,
                                      glm::vec3 color) {
        Mesh m;
        
        for (int i = 0; i < 2; i++) {
            float ratio = (i == 0) ? 1.0f : 0.5f;  // Top to bottom taper
            float r = topRadius + (bottomRadius - topRadius) * i;
            float y = height * i;
            
            for (int j = 0; j < segments; j++) {
                float angle = 2.0f * glm::pi<float>() * j / segments;
                float x = r * std::cos(angle);
                float z = r * std::sin(angle);
                
                Vertex v;
                v.pos = glm::vec3(x, y, z);
                v.normal = glm::normalize(glm::vec3(x, 0, z));
                v.color = color;
                
                m.vertices.push_back(v);
            }
        }
        
        // Create indices
        for (int j = 0; j < segments; j++) {
            int next = (j + 1) % segments;
            
            // Top ring to bottom ring
            m.indices.push_back(j);
            m.indices.push_back(segments + j);
            m.indices.push_back(next);
            
            m.indices.push_back(next);
            m.indices.push_back(segments + j);
            m.indices.push_back(segments + next);
        }
        
        return m;
    }
    
    // Helper: Create box
    static Mesh createBox(glm::vec3 extents, glm::vec3 color) {
        Mesh m;
        
        float x = extents.x, y = extents.y, z = extents.z;
        
        // 8 vertices of a box
        glm::vec3 positions[] = {
            {-x, -y, -z}, {x, -y, -z}, {x, y, -z}, {-x, y, -z},
            {-x, -y, z}, {x, -y, z}, {x, y, z}, {-x, y, z}
        };
        
        for (auto pos : positions) {
            Vertex v;
            v.pos = pos;
            v.normal = glm::normalize(pos);
            v.color = color;
            m.vertices.push_back(v);
        }
        
        // 12 triangles (6 faces x 2)
        uint32_t indices[] = {
            0, 1, 2, 0, 2, 3,    // front
            4, 6, 5, 4, 7, 6,    // back
            0, 4, 5, 0, 5, 1,    // bottom
            3, 2, 6, 3, 6, 7,    // top
            0, 3, 7, 0, 7, 4,    // left
            1, 5, 6, 1, 6, 2     // right
        };
        
        for (auto idx : indices) {
            m.indices.push_back(idx);
        }
        
        return m;
    }
    
    // Create a stylised bear head (bold, exaggerated features)
    static Mesh createBearHead() {
        // Base: squashed sphere (white/cream)
        Mesh head = createSphere(0.4f, 16, 12, glm::vec3(0.95f, 0.95f, 0.9f), 0.85f);
        
        // Add eye ovals (geometry would be added in full implementation)
        // For now, the base sphere serves as placeholder
        // Real implementation would add eye geometry, ear geometry, snout, etc.
        
        return head;
    }
    
    // Create a stylised body (plump, exaggerated)
    static Mesh createBearBody() {
        // Main body: larger squashed sphere
        Mesh body = createSphere(0.6f, 20, 14, glm::vec3(1.0f, 1.0f, 1.0f), 1.1f);
        
        return body;
    }
    
    // Create stylised limbs (thick, bold proportions)
    static Mesh createBearLimb() {
        // Upper limb: thick tapered cylinder
        Mesh limb = createTaperedCylinder(0.15f, 0.12f, 0.4f, 8, 
                                        glm::vec3(0.85f, 0.85f, 0.8f));
        
        return limb;
    }
    
    // Create a stylised skate blade (exaggerated curve)
    static Mesh createSkate() {
        // Boot: simple box
        Mesh boot = createBox(glm::vec3(0.08f, 0.1f, 0.12f), glm::vec3(0.3f, 0.3f, 0.35f));
        
        // Blade: would be added procedurally in real implementation
        // For now, placeholder geometry
        
        return boot;
    }
    
    // Create simple ground plane (tessellated grid, light blue/gray for ice)
    static Mesh createGroundPlane(float width, float depth) {
        Mesh m;
        
        int gridX = 16, gridZ = 16;
        float stepX = width / gridX;
        float stepZ = depth / gridZ;
        
        // Create grid vertices
        for (int i = 0; i <= gridX; i++) {
            for (int j = 0; j <= gridZ; j++) {
                Vertex v;
                v.pos = glm::vec3(
                    -width/2 + i * stepX,
                    0.0f,
                    -depth/2 + j * stepZ
                );
                v.normal = glm::vec3(0, 1, 0);
                v.color = glm::vec3(0.75f, 0.85f, 0.95f);  // Light blue-gray
                
                m.vertices.push_back(v);
            }
        }
        
        // Create grid triangles
        for (int i = 0; i < gridX; i++) {
            for (int j = 0; j < gridZ; j++) {
                int first = i * (gridZ + 1) + j;
                int second = first + gridZ + 1;
                
                m.indices.push_back(first);
                m.indices.push_back(second);
                m.indices.push_back(first + 1);
                
                m.indices.push_back(first + 1);
                m.indices.push_back(second);
                m.indices.push_back(second + 1);
            }
        }
        
        return m;
    }
};

class Renderer {
    GLuint shaderProgram_ = 0;
    
public:
    Renderer();
    ~Renderer();
    
    void render(double elapsed, double fadePhase);
    
private:
    void drawCharacter(const glm::mat4& view, const glm::mat4& proj);
    void drawEnvironment(const glm::mat4& view, const glm::mat4& proj);
    void compileShaders();
};

}
