// =====================================================================
//  Hud.h : 2D overlay (view buttons, prompts, key help)
//  Text comes from stb_easy_font.h (it turns a string into quads); the
//  quads are drawn as triangles with a tiny 2D shader.
// =====================================================================
#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>

#include "shader.h"
#include "stb_easy_font.h"

#include <string>
#include <vector>

const char* hudVS = R"(
#version 430 core
layout (location = 0) in vec2 aPos;
uniform vec2  uScreen;
uniform vec2  uOffset;
uniform float uScale;
void main()
{
    vec2 p = aPos * uScale + uOffset;
    gl_Position = vec4(p.x / uScreen.x * 2.0 - 1.0, 1.0 - p.y / uScreen.y * 2.0, 0.0, 1.0);
}
)";

const char* hudFS = R"(
#version 430 core
out vec4 FragColor;
uniform vec4 uColor;
void main() { FragColor = uColor; }
)";

struct Hud
{
    Shader       shader;
    unsigned int vao = 0, vbo = 0, ebo = 0;
    float        screenW = 1280.0f, screenH = 720.0f;
    std::vector<char> buffer = std::vector<char>(65536);   // on the heap, it is large

    Hud() : shader(hudVS, hudFS)
    {
        // index pattern for quads -> triangles (enough for 4000 quads)
        std::vector<unsigned int> idx;
        for (unsigned int q = 0; q < 4000; q++)
        {
            unsigned int b = q * 4;
            idx.push_back(b); idx.push_back(b + 1); idx.push_back(b + 2);
            idx.push_back(b); idx.push_back(b + 2); idx.push_back(b + 3);
        }
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(unsigned int), idx.data(), GL_STATIC_DRAW);
        // stb_easy_font vertices are 16 bytes: x, y, z (floats) + 4 color bytes
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, (void*)0);
        glBindVertexArray(0);
    }

    void Begin(float w, float h)
    {
        screenW = w; screenH = h;
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        shader.use();
        glUniform2f(glGetUniformLocation(shader.ID, "uScreen"), w, h);
    }

    void End()
    {
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

    void Rect(float x, float y, float w, float h, const glm::vec4& color)
    {
        float v[16] = { 0, 0, 0, 0,  w, 0, 0, 0,  w, h, 0, 0,  0, h, 0, 0 };
        Draw(v, sizeof v, 1, x, y, 1.0f, color);
    }

    void Text(float x, float y, const std::string& s, const glm::vec4& color, float scale = 2.0f)
    {
        int quads = stb_easy_font_print(0, 0, (char*)s.c_str(), NULL, buffer.data(), (int)buffer.size());
        if (quads > 0) Draw(buffer.data(), quads * 4 * 16, quads, x, y, scale, color);
    }

    float TextWidth(const std::string& s, float scale = 2.0f)
    {
        return stb_easy_font_width((char*)s.c_str()) * scale;
    }

private:
    void Draw(const void* data, size_t bytes, int quads, float x, float y, float scale, const glm::vec4& c)
    {
        glUniform2f(glGetUniformLocation(shader.ID, "uOffset"), x, y);
        glUniform1f(glGetUniformLocation(shader.ID, "uScale"), scale);
        glUniform4f(glGetUniformLocation(shader.ID, "uColor"), c.r, c.g, c.b, c.a);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, bytes, data, GL_DYNAMIC_DRAW);
        glDrawElements(GL_TRIANGLES, quads * 6, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }
};
