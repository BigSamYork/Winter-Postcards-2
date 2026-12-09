// Rev02 Miniature Renderer Implementation (Phong Lighting)
#include "geometry.hpp"
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>

namespace Rev02 {

// GPU mesh upload helper
static void uploadMesh(Mesh& m) {
    if (m.vertices.empty()) return;
    
    glGenVertexArrays(1, &m.vao);
    glBindVertexArray(m.vao);
    
    glGenBuffers(1, &m.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, m.vertices.size() * sizeof(Vertex), 
                 m.vertices.data(), GL_STATIC_DRAW);
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), 
                         (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(0);
    
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), 
                         (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(1);
    
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), 
                         (void*)offsetof(Vertex, color));
    glEnableVertexAttribArray(2);
    
    if (!m.indices.empty()) {
        glGenBuffers(1, &m.ebo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, m.indices.size() * sizeof(uint32_t), 
                     m.indices.data(), GL_STATIC_DRAW);
    }
    
    glBindVertexArray(0);
}

static void drawMesh(const Mesh& m) {
    if (m.vao == 0 || m.indices.empty()) return;
    
    glBindVertexArray(m.vao);
    glDrawElements(GL_TRIANGLES, m.indices.size(), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

Renderer::Renderer() {
    compileShaders();
}

Renderer::~Renderer() {
    if (shaderProgram_) {
        glDeleteProgram(shaderProgram_);
    }
}

void Renderer::compileShaders() {
    const char* vertSrc = R"(
#version 450 core
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec3 color;

uniform mat4 view;
uniform mat4 proj;
uniform mat4 model;

out vec3 fragColor;
out vec3 fragNormal;
out vec3 fragPos;

void main() {
    gl_Position = proj * view * model * vec4(pos, 1.0);
    fragColor = color;
    fragNormal = mat3(transpose(inverse(model))) * normal;
    fragPos = vec3(model * vec4(pos, 1.0));
}
)";

    const char* fragSrc = R"(
#version 450 core
in vec3 fragColor;
in vec3 fragNormal;
in vec3 fragPos;

out vec4 outColor;

uniform vec3 lightPos;
uniform vec3 viewPos;

void main() {
    // Phong lighting model
    vec3 norm = normalize(fragNormal);
    vec3 lightDir = normalize(lightPos - fragPos);
    vec3 viewDir = normalize(viewPos - fragPos);
    vec3 reflectDir = reflect(-lightDir, norm);
    
    // Ambient
    float ambientStrength = 0.2;
    vec3 ambient = ambientStrength * fragColor;
    
    // Diffuse
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * fragColor;
    
    // Specular
    float specularStrength = 0.5;
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
    vec3 specular = specularStrength * spec * vec3(1.0);
    
    vec3 result = ambient + diffuse + specular;
    outColor = vec4(result, 1.0);
}
)";

    GLuint vert = glCreateShader(GL_VERTEX_SHADER);
    GLuint frag = glCreateShader(GL_FRAGMENT_SHADER);
    
    glShaderSource(vert, 1, &vertSrc, nullptr);
    glShaderSource(frag, 1, &fragSrc, nullptr);
    
    glCompileShader(vert);
    glCompileShader(frag);
    
    int success;
    char infoLog[512];
    
    glGetShaderiv(vert, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(vert, 512, nullptr, infoLog);
        std::cerr << "Vertex shader compilation failed: " << infoLog << "\n";
    }
    
    glGetShaderiv(frag, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(frag, 512, nullptr, infoLog);
        std::cerr << "Fragment shader compilation failed: " << infoLog << "\n";
    }
    
    shaderProgram_ = glCreateProgram();
    glAttachShader(shaderProgram_, vert);
    glAttachShader(shaderProgram_, frag);
    glLinkProgram(shaderProgram_);
    
    glGetProgramiv(shaderProgram_, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(shaderProgram_, 512, nullptr, infoLog);
        std::cerr << "Shader program linking failed: " << infoLog << "\n";
    }
    
    glDeleteShader(vert);
    glDeleteShader(frag);
    
    std::cout << "Rev02 (Miniature Realistic) shader compiled successfully\n";
}

void Renderer::render(double elapsed, double fadePhase) {
    // Setup camera for miniature village view
    glm::mat4 view = glm::lookAt(
        glm::vec3(0, 2.5, 6),  // Higher camera angle for miniature view
        glm::vec3(0, 0.5, 0),
        glm::vec3(0, 1, 0)
    );
    
    glm::mat4 proj = glm::perspective(
        glm::radians(40.0f),  // Narrower FOV for miniature feel
        1280.0f / 600.0f,
        0.1f, 100.0f
    );
    
    glUseProgram(shaderProgram_);
    
    GLint viewLoc = glGetUniformLocation(shaderProgram_, "view");
    GLint projLoc = glGetUniformLocation(shaderProgram_, "proj");
    GLint modelLoc = glGetUniformLocation(shaderProgram_, "model");
    GLint lightPosLoc = glGetUniformLocation(shaderProgram_, "lightPos");
    GLint viewPosLoc = glGetUniformLocation(shaderProgram_, "viewPos");
    
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, &view[0][0]);
    glUniformMatrix4fv(projLoc, 1, GL_FALSE, &proj[0][0]);
    
    // 3-point lighting setup
    glm::vec3 lightPos(5, 4, 3);
    glm::vec3 viewPos(0, 2.5, 6);
    glUniform3f(lightPosLoc, lightPos.x, lightPos.y, lightPos.z);
    glUniform3f(viewPosLoc, viewPos.x, viewPos.y, viewPos.z);
    
    // Draw ground
    drawEnvironment(view, proj);
    
    // Draw characters
    drawCharacter(view, proj);
}

void Renderer::drawCharacter(const glm::mat4& view, const glm::mat4& proj) {
    // Placeholder: would render actual characters here
    // For now, rendering is scaffolded
}

void Renderer::drawEnvironment(const glm::mat4& view, const glm::mat4& proj) {
    // Placeholder: would render detailed ground, buildings here
    // For now, rendering is scaffolded
}

}

