// =====================================================================
//  Model.h : loads a .obj / .fbx (any format Assimp knows) into Meshes
//  Textures are read with stb_image. The model matrix is NOT stored
//  here on purpose: each scene object owns its own translation,
//  rotation and scale and passes the matrix to the shader itself.
// =====================================================================
#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "Mesh.h"
#include "shader.h"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

// ---------------------------------------------------------------------
// small texture helpers
// ---------------------------------------------------------------------
// a 1x1 texture of a single color (used when a material has no image)
static unsigned int MakeSolidTexture(unsigned char r, unsigned char g, unsigned char b)
{
    unsigned char px[3] = { r, g, b };
    unsigned int id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return id;
}

// upload already-decoded stb pixels as a mipmapped GL texture
static unsigned int UploadTexture(unsigned char* data, int w, int h, int channels)
{
    GLenum format = (channels == 1) ? GL_RED : (channels == 3) ? GL_RGB : GL_RGBA;
    unsigned int id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, format, GL_UNSIGNED_BYTE, data);
    if (channels == 1)   // greyscale image: show it as grey, not as pure red
    {
        GLint grey[4] = { GL_RED, GL_RED, GL_RED, GL_ONE };
        glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, grey);
    }
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return id;
}

// ---------------------------------------------------------------------
// real photo textures (CC0, from ambientCG) loaded from the textures folder
// ---------------------------------------------------------------------
static unsigned int LoadImageTexture(const std::string& path)
{
    int w, h, ch;
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &ch, 0);
    if (!data)
    {
        std::cout << "ERROR: texture failed to load: " << path << std::endl;
        return MakeSolidTexture(128, 128, 128);
    }
    unsigned int id = UploadTexture(data, w, h, ch);
    stbi_image_free(data);
    return id;
}

// cheap deterministic noise in [0,1) from integer coordinates
static float HashNoise(int x, int y)
{
    unsigned int h = (unsigned int)(x * 374761393 + y * 668265263);
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xFFFF) / 65536.0f;
}

// which real texture a material gets: the first rule whose key is part of the material name
struct DetailRule
{
    std::string  key;
    unsigned int texture;
};

// generated textures from the first version are no longer used: kept out of the build on purpose
#if 0
enum ProceduralTexture { PROC_METAL, PROC_TILES, PROC_WOOD, PROC_HAZARD, PROC_SCREEN };

static unsigned int MakeProceduralTexture(ProceduralTexture kind)
{
    const int N = 256;
    std::vector<unsigned char> px(N * N * 3);

    for (int y = 0; y < N; y++)
    {
        for (int x = 0; x < N; x++)
        {
            float r = 0, g = 0, b = 0;

            if (kind == PROC_METAL)            // brushed steel: horizontal streaks + fine grain
            {
                float streak = HashNoise(0, y) * 28.0f - 14.0f;
                float grain  = HashNoise(x, y) * 12.0f - 6.0f;
                float v = 165.0f + streak + grain;
                r = v; g = v + 4.0f; b = v + 10.0f;
            }
            else if (kind == PROC_TILES)       // clean lab tiles with dark grout lines
            {
                const int T = 16;
                bool grout = (x % T < 1) || (y % T < 1);
                float tint = HashNoise(x / T, y / T) * 20.0f - 10.0f;
                float v = grout ? 70.0f : 205.0f + tint;
                r = v; g = v + 8.0f; b = v + 6.0f;
            }
            else if (kind == PROC_WOOD)        // wavy grain lines
            {
                float wave  = std::sin(x * 0.045f + HashNoise(0, y / 6) * 6.0f) * 0.5f + 0.5f;
                float ring  = std::sin((y + wave * 18.0f) * 0.35f) * 0.5f + 0.5f;
                float grain = HashNoise(x, y) * 14.0f - 7.0f;
                r = 120.0f + ring * 55.0f + grain;
                g = 78.0f  + ring * 38.0f + grain;
                b = 40.0f  + ring * 22.0f + grain;
            }
            else if (kind == PROC_HAZARD)      // yellow / black warning stripes
            {
                bool yellow = (((x + y) / 32) % 2) == 0;
                float grain = HashNoise(x, y) * 14.0f - 7.0f;
                r = (yellow ? 235.0f : 30.0f) + grain;
                g = (yellow ? 190.0f : 30.0f) + grain;
                b = (yellow ?  20.0f : 30.0f) + grain;
            }
            else                               // PROC_SCREEN: green display with scanlines and a grid
            {
                bool scan = (y % 4) < 1;
                bool grid = (x % 32 == 0) || (y % 32 == 0);
                float base = scan ? 0.55f : 1.0f;
                r = (grid ? 60.0f : 10.0f) * base;
                g = (grid ? 230.0f : 120.0f + HashNoise(x / 4, y / 4) * 60.0f) * base;
                b = (grid ? 120.0f : 40.0f) * base;
            }

            int i = (y * N + x) * 3;
            px[i + 0] = (unsigned char)std::fmax(0.0f, std::fmin(255.0f, r));
            px[i + 1] = (unsigned char)std::fmax(0.0f, std::fmin(255.0f, g));
            px[i + 2] = (unsigned char)std::fmax(0.0f, std::fmin(255.0f, b));
        }
    }
    return UploadTexture(px.data(), N, N, 3);
}
#endif

// ---------------------------------------------------------------------
// Model
// ---------------------------------------------------------------------
struct Model
{
    std::vector<Mesh>    meshes;
    std::vector<Texture> loadedTextures;   // cache: one GL texture per file
    std::string          directory;
    unsigned int         graySpecular = 0; // used when a mesh has no specular map
    glm::vec3            boundsMin = glm::vec3( 1e9f);  // model-space bounding box,
    glm::vec3            boundsMax = glm::vec3(-1e9f);  // lets a scene size a model by height

    explicit Model(const std::string& path)
    {
        graySpecular = MakeSolidTexture(80, 80, 80);
        Load(path);
    }

    // an empty model that is filled with meshes made in code (jars, the Tesla coil, ...)
    Model() { graySpecular = MakeSolidTexture(80, 80, 80); }

    void AddMesh(const Mesh& m)
    {
        meshes.push_back(m);
        for (const Vertex& v : m.vertices)
        {
            boundsMin = glm::min(boundsMin, v.position);
            boundsMax = glm::max(boundsMax, v.position);
        }
    }

    // give every material of this model a real photo texture (metal, plastic, ...)
    // rules pick the texture by material name, fallback is used when no rule matches
    void SetDetail(const std::vector<DetailRule>& rules, unsigned int fallback, float mix, float perMetre)
    {
        for (Mesh& m : meshes)
        {
            m.detailTex = fallback;
            for (const DetailRule& r : rules)
                if (m.materialName.find(r.key) != std::string::npos) { m.detailTex = r.texture; break; }
            m.detailMix = mix;
            m.detailScale = perMetre;
        }
    }

    void Draw(const Shader& shader) const
    {
        for (const Mesh& m : meshes)
            m.Draw(shader, graySpecular);
    }

private:
    void Load(const std::string& path)
    {
        Assimp::Importer importer;
        // the packs ship flat (faceted) normals; throw them away and smooth them (60 degree limit)
        // so barrels, dishes and helmets look round while box edges stay sharp
        importer.SetPropertyInteger(AI_CONFIG_PP_RVC_FLAGS, aiComponent_NORMALS);
        importer.SetPropertyFloat(AI_CONFIG_PP_GSN_MAX_SMOOTHING_ANGLE, 60.0f);
        const aiScene* scene = importer.ReadFile(path,
            aiProcess_Triangulate | aiProcess_RemoveComponent | aiProcess_JoinIdenticalVertices |
            aiProcess_GenSmoothNormals | aiProcess_FlipUVs);

        if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode)
        {
            std::cout << "ERROR: could not load model " << path << "\n" << importer.GetErrorString() << std::endl;
            return;
        }
        directory = path.substr(0, path.find_last_of("/\\"));
        ProcessNode(scene->mRootNode, scene);
    }

    // the node's own placement inside the model (glTF files are built from several parts)
    static glm::mat4 ToGlm(const aiMatrix4x4& m)
    {
        return glm::mat4(m.a1, m.b1, m.c1, m.d1, m.a2, m.b2, m.c2, m.d2,
                         m.a3, m.b3, m.c3, m.d3, m.a4, m.b4, m.c4, m.d4);
    }

    void ProcessNode(aiNode* node, const aiScene* scene, glm::mat4 parent = glm::mat4(1.0f))
    {
        glm::mat4 world = parent * ToGlm(node->mTransformation);
        for (unsigned int i = 0; i < node->mNumMeshes; i++)
            meshes.push_back(ProcessMesh(scene->mMeshes[node->mMeshes[i]], scene, world));
        for (unsigned int i = 0; i < node->mNumChildren; i++)
            ProcessNode(node->mChildren[i], scene, world);
    }

    Mesh ProcessMesh(aiMesh* mesh, const aiScene* scene, const glm::mat4& world)
    {
        std::vector<Vertex>       vertices;
        std::vector<unsigned int> indices;
        std::vector<Texture>      textures;

        for (unsigned int i = 0; i < mesh->mNumVertices; i++)
        {
            Vertex v;
            v.position = glm::vec3(world * glm::vec4(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z, 1.0f));
            boundsMin = glm::min(boundsMin, v.position);
            boundsMax = glm::max(boundsMax, v.position);
            v.normal   = mesh->HasNormals()
                       ? glm::normalize(glm::mat3(glm::transpose(glm::inverse(world))) *
                                        glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z))
                       : glm::vec3(0.0f, 1.0f, 0.0f);
            v.texCoords = mesh->mTextureCoords[0]
                        ? glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y)
                        : glm::vec2(0.0f);
            vertices.push_back(v);
        }
        for (unsigned int i = 0; i < mesh->mNumFaces; i++)
            for (unsigned int j = 0; j < mesh->mFaces[i].mNumIndices; j++)
                indices.push_back(mesh->mFaces[i].mIndices[j]);

        aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
        aiString matName;
        material->Get(AI_MATKEY_NAME, matName);
        LoadMaterialTextures(material, aiTextureType_DIFFUSE,  "diffuse",  scene, textures);
        LoadMaterialTextures(material, aiTextureType_SPECULAR, "specular", scene, textures);

        // no diffuse image at all: fall back to the material's own diffuse color
        bool hasDiffuse = false;
        for (const Texture& t : textures) if (t.type == "diffuse") hasDiffuse = true;
        if (!hasDiffuse)
        {
            aiColor3D c(0.8f, 0.8f, 0.8f);
            material->Get(AI_MATKEY_COLOR_DIFFUSE, c);
            Texture t;
            t.id   = MakeSolidTexture((unsigned char)(c.r * 255), (unsigned char)(c.g * 255), (unsigned char)(c.b * 255));
            t.type = "diffuse";
            t.path = "<solid color>";
            textures.push_back(t);
        }
        return Mesh(vertices, indices, textures, matName.C_Str());
    }

    // finds the texture of one type; reuses it if the file was already loaded
    void LoadMaterialTextures(aiMaterial* mat, aiTextureType type, const std::string& typeName,
                              const aiScene* scene, std::vector<Texture>& out)
    {
        for (unsigned int i = 0; i < mat->GetTextureCount(type); i++)
        {
            aiString str;
            mat->GetTexture(type, i, &str);
            std::string file = str.C_Str();

            bool cached = false;
            for (const Texture& t : loadedTextures)
                if (t.path == file) { out.push_back(t); cached = true; break; }
            if (cached) continue;

            Texture tex;
            tex.type = typeName;
            tex.path = file;
            tex.id   = LoadTextureFile(file, scene);
            if (tex.id == 0) continue;
            out.push_back(tex);
            loadedTextures.push_back(tex);
        }
    }

    // embedded textures (e.g. in .fbx/.glb) come back as "*0", "*1", ... ; everything else is a file
    unsigned int LoadTextureFile(const std::string& file, const aiScene* scene)
    {
        int w, h, ch;
        unsigned char* data = nullptr;

        if (const aiTexture* emb = scene->GetEmbeddedTexture(file.c_str()))
        {
            if (emb->mHeight == 0)   // compressed (png/jpg bytes)
                data = stbi_load_from_memory((const unsigned char*)emb->pcData, (int)emb->mWidth, &w, &h, &ch, 0);
        }
        else
        {
            data = stbi_load((directory + "/" + file).c_str(), &w, &h, &ch, 0);
        }

        if (!data)
        {
            std::cout << "ERROR: texture failed to load: " << file << std::endl;
            return 0;
        }
        unsigned int id = UploadTexture(data, w, h, ch);
        stbi_image_free(data);
        return id;
    }
};
