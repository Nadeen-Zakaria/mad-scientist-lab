// =====================================================================
//  Mesh.h : one drawable piece of an imported model
//  Holds the vertices/indices, the GL buffers and the textures it uses.
//  Written to match the lighting shader of 6_multiple_lights.cpp:
//    location 0 = position, 1 = normal, 2 = texture coords
//    sampler "material.diffuse" on unit 0, "material.specular" on unit 1
// =====================================================================
#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>

#include "shader.h"

#include <string>
#include <vector>

// ---------------------------------------------------------------------
// data types
// ---------------------------------------------------------------------
struct Vertex
{
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 texCoords;
};

struct Texture
{
    unsigned int id = 0;
    std::string  type;   // "diffuse" or "specular"
    std::string  path;   // kept so the same file is never loaded twice
};

// ---------------------------------------------------------------------
// Mesh
// ---------------------------------------------------------------------
struct Mesh
{
    std::vector<Vertex>       vertices;
    std::vector<unsigned int> indices;
    std::vector<Texture>      textures;

    unsigned int vao = 0, vbo = 0, ebo = 0;

    // real-photo "detail" texture (metal, plastic, ...) that is projected onto the mesh
    // from its own position, so it does not depend on the model's UV layout
    std::string  materialName;
    unsigned int detailTex   = 0;
    float        detailMix   = 0.0f;    // 0 = off, 1 = full
    float        detailScale = 1.0f;    // texture repeats per metre
    bool         liquid      = false;   // drawn as moving liquid (currents, bubbles) by the shader
    bool         plasma      = false;   // drawn as a glowing plasma ball (swirling filaments)
    glm::vec3    glow        = glm::vec3(0.0f);   // light the surface gives off by itself (glass jars, panels)

    Mesh(std::vector<Vertex> verts, std::vector<unsigned int> inds, std::vector<Texture> texs,
         std::string matName = "")
        : vertices(std::move(verts)), indices(std::move(inds)), textures(std::move(texs)),
          materialName(std::move(matName))
    {
        Upload();
    }

    // bind this mesh's textures to units 0 (diffuse) and 1 (specular), then draw
    // fallbackSpecular is a 1x1 gray texture used when the model has no specular map
    // diffuseOverride (optional): if not 0, this texture replaces the mesh's own diffuse
    // map (or its flat material color) - used for models that ship without a texture
    void Draw(const Shader& shader, unsigned int fallbackSpecular, unsigned int diffuseOverride = 0) const
    {
        unsigned int diffuseId  = 0;
        unsigned int specularId = fallbackSpecular;
        for (const Texture& t : textures)
        {
            if (t.type == "diffuse"  && diffuseId == 0)           diffuseId  = t.id;
            if (t.type == "specular" && specularId == fallbackSpecular) specularId = t.id;
        }
        if (diffuseOverride != 0) diffuseId = diffuseOverride;

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, diffuseId);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, specularId);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, detailTex);
        shader.setFloat("detailMix", detailTex != 0 ? detailMix : 0.0f);
        shader.setFloat("detailScale", detailScale);
        shader.setVec3("meshGlow", glow);
        shader.setFloat("liquidMode", plasma ? 2.0f : liquid ? 1.0f : 0.0f);

        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
        glActiveTexture(GL_TEXTURE0);
    }

private:
    void Upload()
    {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);

        glBindVertexArray(vao);

        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

        // position
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));
        // normal
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
        // texture coords
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texCoords));

        glBindVertexArray(0);
    }
};
