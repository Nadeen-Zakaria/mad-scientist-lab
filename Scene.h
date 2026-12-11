// =====================================================================
//  Scene.h : the two rooms of the Mad Scientist Lab
//  Every imported model is a SceneObject with its OWN model matrix
//  (translation, rotation, scale). Models are sized by a target height,
//  so we do not need to know the units of each model pack.
//  Surfaces get real photo textures (textures/*.jpg, CC0 from ambientCG).
// =====================================================================
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Model.h"

#include <memory>
#include <string>
#include <vector>

// ---------------------------------------------------------------------
// the real textures used by the rooms and the models
// ---------------------------------------------------------------------
struct LabTextures
{
    unsigned int metalWhite;     // painted metal
    unsigned int metalIron;      // dark iron
    unsigned int plasticWhite;
    unsigned int plasticBlack;
    unsigned int wood;
    unsigned int floorTiles;
    unsigned int wall;           // concrete
    unsigned int floorMetal;     // dark diamond-plate steel
    unsigned int brickDark;
    unsigned int brickGrey;
    unsigned int metalBlack;
    unsigned int metalGreen;     // painted green metal wall
    unsigned int fabricWhite, fabricDark, leatherBlack;
    unsigned int copper, wool, skin, linen;   // for the parts made in code: Tesla windings, blanket, creature skin and clothes

    void Load(const std::string& dir)
    {
        metalWhite   = LoadImageTexture(dir + "metal_clean.jpg");
        metalIron    = LoadImageTexture(dir + "metal_iron.jpg");
        plasticWhite = LoadImageTexture(dir + "plastic_white.jpg");
        plasticBlack = LoadImageTexture(dir + "plastic_black.jpg");
        wood         = LoadImageTexture(dir + "wood.jpg");
        floorTiles   = LoadImageTexture(dir + "floor_tiles.jpg");
        wall         = LoadImageTexture(dir + "wall_concrete.jpg");
        floorMetal   = LoadImageTexture(dir + "floor_metal.jpg");
        brickDark    = LoadImageTexture(dir + "wall_brick_dark.jpg");
        brickGrey    = LoadImageTexture(dir + "wall_brick_grey.jpg");
        metalBlack   = LoadImageTexture(dir + "metal_black.jpg");
        metalGreen   = LoadImageTexture(dir + "metal_green.jpg");
        fabricWhite  = LoadImageTexture(dir + "fabric_white.jpg");
        fabricDark   = LoadImageTexture(dir + "fabric_dark.jpg");
        leatherBlack = LoadImageTexture(dir + "leather_black.jpg");
        copper       = LoadImageTexture(dir + "copper.jpg");
        wool         = LoadImageTexture(dir + "wool.jpg");
        skin         = LoadImageTexture(dir + "skin.jpg");
        linen        = LoadImageTexture(dir + "linen.jpg");
    }
};

// ---------------------------------------------------------------------
// interactions
// ---------------------------------------------------------------------
enum InteractionType
{
    INTERACT_SLIDE,        // translation: a door slides open and closed
    INTERACT_SPIN_PULSE,   // rotation + scaling
    INTERACT_SWEEP,        // oscillating rotation
    INTERACT_TINT,         // the object changes color
    INTERACT_SWING,        // a door swings open on its hinge (rotation)
    INTERACT_TOGGLE,       // a lamp is switched on / off
    INTERACT_PULSE,        // the object swells and relaxes (scaling) and its light flares
    INTERACT_SHAKE         // the object vibrates (a running machine)
};

struct Interaction
{
    InteractionType type = INTERACT_SLIDE;
    std::string label;                       // shown in the "[E] ..." prompt
    float       range = 2.5f;                // player must be this close (XZ distance)
    float       maxAngleDeg = 55.0f;         // ...and the object must be this close to the view center
    glm::vec3   camDir = glm::vec3(0, 0, 1); // the interaction camera sits on this side of the object
    float       duration = 5.0f;             // seconds the animation plays
    glm::vec3   slideAxis = glm::vec3(1, 0, 0); // in the object's own space
    float       slideDist = 1.4f;
    float       squashZ = 0.0f;                   // SLIDE: bunches up along its length (a blanket pushed to the feet), 0..1
    float       slideDrop = 0.0f;                 // SLIDE: how far it falls while sliding (a blanket dropping to the floor)
    bool        flash = false;                // lightning flash over the room while it plays
    std::vector<glm::vec3> tints;            // for INTERACT_TINT: the colors it cycles through
};

// ---------------------------------------------------------------------
// one imported model placed in a room
// ---------------------------------------------------------------------
struct SceneObject
{
    std::string             name;            // shown as the label above the object
    std::unique_ptr<Model>  model;
    glm::vec3               pos = glm::vec3(0.0f);  // where its base-center stands
    float                   yawDeg = 0.0f;
    float                   height = 1.0f;          // target height in world units

    int         leadsTo = -1;                       // doors: index of the room behind this door
    int         lightIndex = -1;                    // the room point light this object owns (lamp, coil)
    bool        on = true;                          // lamps: switched on
    bool        spotSwitch = false;                 // a wall switch: toggles the room's spotlight and stays that way
    bool        showLabel = true;                   // small clutter has no floating name
    bool        interactive = false;
    Interaction interaction;
    bool        active = false;                     // animation running
    float       t = 0.0f;                           // seconds since the interaction started
    float       phase = 0.0f;                       // desyncs the horror "creep" animation

    glm::vec3 Center() const { return pos + glm::vec3(0.0f, height * 0.5f, 0.0f); }
};

static float Smooth(float x) { x = glm::clamp(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }

// 0 -> 1 -> hold -> 1 -> 0 over p in [0,1]; the object ends where it started
static float Envelope(float p)
{
    if (p < 0.2f) return Smooth(p / 0.2f);
    if (p > 0.8f) return Smooth((1.0f - p) / 0.2f);
    return 1.0f;
}

// builds the model matrix of an object for this frame
// tintIndex: index into interaction.tints (or -1 = no tint); worldScale: the uniform scale used
static glm::mat4 ObjectMatrix(const SceneObject& o, float time, float horror, int& tintIndex, float& worldScale)
{
    tintIndex = -1;
    glm::vec3 dPos(0.0f);
    float dYaw = 0.0f, scaleMul = 1.0f, swingDeg = 0.0f, squash = 0.0f;

    if (o.active)
    {
        const Interaction& in = o.interaction;
        float p = glm::clamp(o.t / in.duration, 0.0f, 1.0f);
        float e = Envelope(p);
        switch (in.type)
        {
        case INTERACT_SLIDE:
        {
            glm::mat4 r = glm::rotate(glm::mat4(1.0f), glm::radians(o.yawDeg), glm::vec3(0, 1, 0));
            dPos = glm::vec3(r * glm::vec4(in.slideAxis * in.slideDist * e, 0.0f));
            squash = in.squashZ * e;
            dPos.y += 0.006f * e * std::sin(o.t * 38.0f) - in.slideDrop * Smooth((e - 0.45f) / 0.55f);   // wheels bump; a blanket falls
            dYaw  += 7.0f * std::sin(p * 6.2832f) * e;       // steers a little as it rolls
            break;
        }
        case INTERACT_SPIN_PULSE:
            dYaw     = 720.0f * p * e;
            scaleMul = 1.0f + 0.25f * e * std::sin(p * 6.2832f * 3.0f);
            break;
        case INTERACT_SWEEP:
            dYaw = 45.0f * e * std::sin(p * 6.2832f * 2.0f);
            break;
        case INTERACT_TINT:
            if (!in.tints.empty())
                tintIndex = (int)(p * in.tints.size() * 3.0f) % (int)in.tints.size();
            break;
        case INTERACT_SWING:
            swingDeg = 100.0f * e;
            break;
        case INTERACT_TOGGLE:
            break;
        case INTERACT_PULSE:
            scaleMul = 1.0f + 0.18f * e * (0.5f + 0.5f * std::sin(p * 6.2832f * 4.0f));
            break;
        case INTERACT_SHAKE:
            dPos.x += 0.03f * e * std::sin(o.t * 55.0f);
            dPos.z += 0.03f * e * std::sin(o.t * 47.0f + 1.0f);
            dYaw   += 1.5f * e * std::sin(o.t * 40.0f);
            break;
        }
    }

    // horror: every object slowly moves on its own
    if (horror > 0.0f)
    {
        dYaw     += horror * 6.0f * std::sin(time * 0.9f + o.phase);
        scaleMul *= 1.0f + horror * 0.03f * std::sin(time * 1.7f + o.phase * 2.0f);
        dPos.y   += horror * 0.04f * std::sin(time * 1.3f + o.phase);
    }

    const Model& m = *o.model;
    glm::vec3 size = m.boundsMax - m.boundsMin;
    float s = o.height / std::max(size.y, 0.0001f) * scaleMul;
    worldScale = s;
    glm::vec3 baseCenter(0.5f * (m.boundsMin.x + m.boundsMax.x), m.boundsMin.y, 0.5f * (m.boundsMin.z + m.boundsMax.z));

    float zs = 1.0f - squash;
    if (squash > 0.0f)   // keep the foot end (+z) where it is while the blanket bunches up
        dPos += glm::vec3(glm::rotate(glm::mat4(1.0f), glm::radians(o.yawDeg), glm::vec3(0, 1, 0)) *
                          glm::vec4(0.0f, 0.0f, 0.5f * size.z * s * squash, 0.0f));
    glm::mat4 M(1.0f);
    M = glm::translate(M, o.pos + dPos);
    M = glm::rotate(M, glm::radians(o.yawDeg + dYaw), glm::vec3(0, 1, 0));
    if (swingDeg != 0.0f)   // turn around the door's hinge (its left edge), not around its middle
    {
        float hx = -0.5f * size.x * s;
        M = glm::translate(M, glm::vec3(hx, 0.0f, 0.0f));
        M = glm::rotate(M, glm::radians(swingDeg), glm::vec3(0, 1, 0));
        M = glm::translate(M, glm::vec3(-hx, 0.0f, 0.0f));
    }
    M = glm::scale(M, glm::vec3(s * (1.0f + 0.25f * squash), s * (1.0f + 0.9f * squash), s * zs));
    M = glm::translate(M, -baseCenter);
    return M;
}

// half size (x, z) of the box an object occupies on the floor, in world units
static glm::vec2 FootprintHalf(const SceneObject& o)
{
    glm::vec3 size = o.model->boundsMax - o.model->boundsMin;
    float s = o.height / std::max(size.y, 0.0001f);
    float c = std::fabs(std::cos(glm::radians(o.yawDeg)));
    float n = std::fabs(std::sin(glm::radians(o.yawDeg)));
    float hx = 0.5f * size.x * s, hz = 0.5f * size.z * s;
    return glm::vec2(hx * c + hz * n, hx * n + hz * c);
}

// ---------------------------------------------------------------------
// room geometry made in code (floor, walls, ceiling are not imported models)
// ---------------------------------------------------------------------
static Mesh MakeBox(const glm::vec3& c, const glm::vec3& size, unsigned int texture, float uvPerUnit)
{
    std::vector<Vertex> V;
    std::vector<unsigned int> I;
    glm::vec3 h = size * 0.5f;
    for (int a = 0; a < 3; a++)
        for (int sgn = -1; sgn <= 1; sgn += 2)
        {
            int ua = (a + 1) % 3, va = (a + 2) % 3;
            glm::vec3 n(0.0f), u(0.0f), v(0.0f);
            n[a] = (float)sgn; u[ua] = 1.0f; v[va] = 1.0f;
            unsigned int base = (unsigned int)V.size();
            for (int j = 0; j < 2; j++)
                for (int i = 0; i < 2; i++)
                {
                    float fu = i ? 1.0f : -1.0f, fv = j ? 1.0f : -1.0f;
                    Vertex vert;
                    vert.position  = c + n * h[a] + u * fu * h[ua] + v * fv * h[va];
                    vert.normal    = n;
                    vert.texCoords = glm::vec2(i * size[ua] * uvPerUnit, j * size[va] * uvPerUnit);
                    V.push_back(vert);
                }
            I.insert(I.end(), { base, base + 1, base + 2, base + 1, base + 3, base + 2 });
        }
    Texture t; t.id = texture; t.type = "diffuse"; t.path = "<generated>";
    return Mesh(V, I, { t });
}

struct PointLightDef
{
    glm::vec3 pos;
    glm::vec3 color;
};

struct Wall
{
    Mesh mesh;
    int  side;   // 0 back (-z), 1 front (+z), 2 left (-x), 3 right (+x)
};

struct Lamp      // a glowing ceiling panel
{
    Mesh      mesh;
    glm::vec3 color;
};

struct Room
{
    std::string name;
    std::vector<std::unique_ptr<SceneObject>> objects;
    std::unique_ptr<Mesh> floor;
    std::unique_ptr<Mesh> ceiling;
    std::vector<Wall>  walls;      // walls and the trim along them
    std::vector<Lamp>  lamps;
    std::vector<Mesh>  decor;      // glowing panel lights, drawn in every view

    glm::vec3 minB = glm::vec3(-8.0f, 0.0f, -6.0f);   // the floor area; the player stays inside
    glm::vec3 maxB = glm::vec3( 8.0f, 0.0f,  6.0f);
    float     wallHeight = 3.5f;
    glm::vec3 playerStart = glm::vec3(0.0f, 0.0f, 4.5f);
    glm::vec3 arrivePos   = glm::vec3(5.8f, 0.0f, 0.0f); // where you stand after coming through the door
    float     arriveYaw   = 180.0f;                      // camera yaw on arrival (180 = looking along -x)
    bool      stormy = false;                            // lightning flashes (Frankenstein lab)

    glm::vec3     dirDirection = glm::vec3(-0.3f, -1.0f, -0.4f);
    glm::vec3     dirColor     = glm::vec3(0.35f, 0.42f, 0.65f);   // moonlight
    PointLightDef pointLights[4] = {};

    // the room's spotlight: a fixed ceiling spot that a wall switch turns on or off (it stays that way)
    glm::vec3 spotPos   = glm::vec3(0.0f, 3.3f, 0.0f);
    glm::vec3 spotDir   = glm::vec3(0.0f, -1.0f, 0.0f);
    glm::vec3 spotColor = glm::vec3(1.0f, 0.92f, 0.78f);
    bool      spotOn    = true;
    std::unique_ptr<Mesh> spotLens;     // the glowing lens of the ceiling spot (lit only while the spot is on)
};

static const char* kStation = "models/station/";
static const char* kSpace   = "models/space/";
static const char* kLab     = "models/lab/";

// ---------------------------------------------------------------------
// shapes made in code: cylinders / cones (jars, pipes, coils) and spheres
// axis: 0 = along x, 1 = along y (up), 2 = along z ; 'base' is the center of the bottom circle
// glow: light the mesh gives off by itself (0 = none)
// ---------------------------------------------------------------------
static Mesh MakeCylinder(int axis, glm::vec3 base, float rBottom, float rTop, float h, int seg,
                         unsigned int texture, glm::vec3 glow = glm::vec3(0.0f))
{
    std::vector<Vertex> V;
    std::vector<unsigned int> I;
    auto place = [&](glm::vec3 p) -> glm::vec3 {        // local (y = axis) -> world axis
        if (axis == 0) return glm::vec3(p.y, p.x, p.z);
        if (axis == 2) return glm::vec3(p.x, p.z, p.y);
        return p;
    };
    float slope = (rBottom - rTop) / std::max(h, 0.0001f);
    for (int i = 0; i <= seg; i++)
    {
        float a = 6.2831853f * i / seg;
        float c = std::cos(a), s = std::sin(a);
        glm::vec3 n = glm::normalize(glm::vec3(c, slope, s));
        V.push_back({ base + place(glm::vec3(c * rBottom, 0.0f, s * rBottom)), place(n), glm::vec2(i / (float)seg, 0.0f) });
        V.push_back({ base + place(glm::vec3(c * rTop,    h,    s * rTop)),    place(n), glm::vec2(i / (float)seg, 1.0f) });
    }
    for (int i = 0; i < seg; i++)
    {
        unsigned int a = 2 * i;
        I.insert(I.end(), { a, a + 1, a + 2, a + 1, a + 3, a + 2 });
    }
    for (int cap = 0; cap < 2; cap++)                   // the two end discs
    {
        float y = cap ? h : 0.0f, r = cap ? rTop : rBottom;
        glm::vec3 n = place(glm::vec3(0.0f, cap ? 1.0f : -1.0f, 0.0f));
        unsigned int c0 = (unsigned int)V.size();
        V.push_back({ base + place(glm::vec3(0.0f, y, 0.0f)), n, glm::vec2(0.5f) });
        for (int i = 0; i <= seg; i++)
        {
            float a = 6.2831853f * i / seg;
            V.push_back({ base + place(glm::vec3(std::cos(a) * r, y, std::sin(a) * r)), n,
                          glm::vec2(0.5f + 0.5f * std::cos(a), 0.5f + 0.5f * std::sin(a)) });
        }
        for (int i = 0; i < seg; i++) I.insert(I.end(), { c0, c0 + 1 + i, c0 + 2 + i });
    }
    Texture t; t.id = texture; t.type = "diffuse"; t.path = "<generated>";
    Mesh m(V, I, { t });
    m.glow = glow;
    return m;
}

static Mesh MakeSphere(glm::vec3 c, float r, int seg, unsigned int texture, glm::vec3 glow = glm::vec3(0.0f))
{
    std::vector<Vertex> V;
    std::vector<unsigned int> I;
    for (int j = 0; j <= seg; j++)
        for (int i = 0; i <= seg * 2; i++)
        {
            float th = 3.1415926f * j / seg, ph = 6.2831853f * i / (seg * 2);
            glm::vec3 n(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph));
            V.push_back({ c + n * r, n, glm::vec2(i / (float)(seg * 2), j / (float)seg) });
        }
    int row = seg * 2 + 1;
    for (int j = 0; j < seg; j++)
        for (int i = 0; i < seg * 2; i++)
        {
            unsigned int a = j * row + i;
            I.insert(I.end(), { a, a + row, a + 1, a + 1, a + row, a + row + 1 });
        }
    Texture t; t.id = texture; t.type = "diffuse"; t.path = "<generated>";
    Mesh m(V, I, { t });
    m.glow = glow;
    return m;
}

static Mesh GlowBox(glm::vec3 c, glm::vec3 size, unsigned int texture, glm::vec3 glow)
{
    Mesh m = MakeBox(c, size, texture, 1.0f);
    m.glow = glow;
    return m;
}

// a few flat colors for generated parts
struct Paints
{
    unsigned int white, copper, red, hair, black, brass, liquid, monster, coat, trousers, rags, blanket;
    void Make()
    {
        white  = MakeSolidTexture(235, 235, 240);
        copper = MakeSolidTexture(225, 170, 130);
        red    = MakeSolidTexture(170, 30, 30);
        hair   = MakeSolidTexture(235, 235, 235);
        black  = MakeSolidTexture(25, 25, 28);
        brass  = MakeSolidTexture(180, 150, 70);
        liquid = MakeSolidTexture(70, 70, 80);
        monster = MakeSolidTexture(165, 205, 140);
        coat    = MakeSolidTexture(100, 100, 120);
        trousers = MakeSolidTexture(120, 100, 85);
        rags     = MakeSolidTexture(165, 140, 115);
        blanket  = MakeSolidTexture(175, 105, 120);
    }
};
static Paints gPaint;

// parts made in code with a flat paint color get a real photo texture on top (metal, fabric, plastic, ...),
// so no part of the world is a plain color
static void Texturize(Mesh& m, const LabTextures& tex)
{
    if (m.textures.empty() || m.detailTex != 0 || m.liquid) return;
    unsigned int id = m.textures[0].id, d = 0;
    const Paints& P = gPaint;
    if      (id == P.white || id == P.liquid)                     d = tex.plasticWhite;
    else if (id == P.monster)                                     d = tex.skin;
    else if (id == P.copper)                                      d = tex.copper;
    else if (id == P.blanket)                                     d = tex.wool;
    else if (id == P.rags)                                        d = tex.linen;
    else if (id == P.brass)                                       d = tex.metalIron;
    else if (id == P.red)                                         d = tex.metalWhite;
    else if (id == P.black)                                       d = tex.leatherBlack;
    else if (id == P.hair)                                        d = tex.fabricWhite;
    else if (id == P.coat || id == P.trousers)                    d = tex.fabricDark;
    else return;
    m.detailTex = d;
    m.detailMix = 1.0f;
    m.detailScale = 2.0f;
}

static std::unique_ptr<Model> ModelFrom(const std::vector<Mesh>& meshes, const LabTextures& tex)
{
    std::unique_ptr<Model> m(new Model());
    for (Mesh x : meshes) { Texturize(x, tex); m->AddMesh(x); }
    return m;
}

// ---------------------------------------------------------------------
// the generated lab equipment (everything stands on y = 0)
// ---------------------------------------------------------------------
// a glass tank full of glowing liquid, on a metal base with a cap and pipe
static std::unique_ptr<Model> MakeTank(const LabTextures& tex, float radius, float height, glm::vec3 glow)
{
    std::vector<Mesh> m;
    m.push_back(MakeCylinder(1, glm::vec3(0, 0, 0), radius * 1.15f, radius * 1.15f, 0.14f, 28, tex.metalBlack));
    { Mesh liq = MakeCylinder(1, glm::vec3(0, 0.14f, 0), radius, radius, height, 28, gPaint.liquid, glow); liq.liquid = true; m.push_back(liq); }
    m.push_back(MakeCylinder(1, glm::vec3(0, 0.14f + height, 0), radius * 1.12f, radius * 1.12f, 0.12f, 28, tex.metalBlack));
    m.push_back(MakeCylinder(1, glm::vec3(0, 0.26f + height, 0), radius * 0.18f, radius * 0.18f, 0.25f, 12, tex.metalIron));
    for (int i = 0; i < 4; i++)           // four metal bars around the glass
    {
        float a = 1.5708f * i + 0.785f;
        m.push_back(MakeCylinder(1, glm::vec3(std::cos(a) * radius * 1.08f, 0.14f, std::sin(a) * radius * 1.08f),
                                 0.025f, 0.025f, height, 8, tex.metalIron));
    }
    return ModelFrom(m, tex);
}

// small specimen jars (three colours in one model)
static std::unique_ptr<Model> MakeJars(const LabTextures& tex, glm::vec3 g1, glm::vec3 g2, glm::vec3 g3)
{
    std::vector<Mesh> m;
    glm::vec3 g[3] = { g1, g2, g3 };
    float x[3] = { -0.16f, 0.0f, 0.16f }, h[3] = { 0.20f, 0.28f, 0.16f }, r[3] = { 0.05f, 0.045f, 0.06f };
    for (int i = 0; i < 3; i++)
    {
        m.push_back(MakeCylinder(1, glm::vec3(x[i], 0, 0), r[i], r[i], h[i], 14, gPaint.liquid, g[i]));
        m.push_back(MakeCylinder(1, glm::vec3(x[i], h[i], 0), r[i] * 1.1f, r[i] * 1.1f, 0.03f, 14, tex.metalBlack));
    }
    return ModelFrom(m, tex);
}

// the Tesla coil: black base, a copper coil that narrows upward, a glowing top ball
static std::unique_ptr<Model> MakeTesla(const LabTextures& tex, glm::vec3 glow)
{
    std::vector<Mesh> m;
    m.push_back(MakeCylinder(1, glm::vec3(0, 0, 0), 0.55f, 0.5f, 0.3f, 24, tex.metalBlack));
    m.push_back(MakeCylinder(1, glm::vec3(0, 0.3f, 0), 0.22f, 0.16f, 1.5f, 20, tex.metalIron));
    for (int i = 0; i < 9; i++)           // copper windings
    {
        float y = 0.4f + i * 0.15f, r = 0.36f - i * 0.025f;
        m.push_back(MakeCylinder(1, glm::vec3(0, y, 0), r, r, 0.09f, 24, gPaint.copper));
    }
    m.push_back(MakeCylinder(1, glm::vec3(0, 1.8f, 0), 0.30f, 0.30f, 0.08f, 24, tex.metalBlack));
    { Mesh ball = MakeSphere(glm::vec3(0, 2.15f, 0), 0.32f, 24, gPaint.liquid, glow); ball.plasma = true; ball.liquid = true; m.push_back(ball); }
    return ModelFrom(m, tex);
}

// the player: a smooth human model dressed as a mad scientist
// the body is split by height into skin (head), white lab coat and dark trousers;
// then wild white hair and glowing green goggles are added on the head
// ---------------------------------------------------------------------
static std::unique_ptr<Model> MakeScientist(const std::string& file, const LabTextures& tex)
{
    Model body(file);
    std::unique_ptr<Model> out(new Model());
    if (body.meshes.empty()) return out;

    unsigned int skin   = MakeSolidTexture(225, 170, 140);
    unsigned int coat   = MakeSolidTexture(238, 238, 242);
    unsigned int pants  = MakeSolidTexture(45, 45, 55);
    unsigned int shoes  = MakeSolidTexture(30, 22, 18);

    float y0 = body.boundsMin.y, H = body.boundsMax.y - body.boundsMin.y;
    float cxm = 0.5f * (body.boundsMin.x + body.boundsMax.x);
    // 0 head/hands (skin), 1 coat, 2 trousers, 3 shoes
    std::vector<unsigned int> idx[4];
    for (const Mesh& m : body.meshes)
        for (size_t i = 0; i + 2 < m.indices.size(); i += 3)
        {
            glm::vec3 c = (m.vertices[m.indices[i]].position + m.vertices[m.indices[i + 1]].position +
                           m.vertices[m.indices[i + 2]].position) / 3.0f;
            float h = (c.y - y0) / H;
            bool hand = std::fabs(c.x - cxm) > 0.30f * H && h > 0.45f;
            int g = (h > 0.855f || hand) ? 0 : (h > 0.34f) ? 1 : (h > 0.05f) ? 2 : 3;   // the coat reaches the knees
            for (int k = 0; k < 3; k++) idx[g].push_back(m.indices[i + k]);
        }
    unsigned int texs[4] = { skin, coat, pants, shoes };
    const Mesh& src = body.meshes[0];
    for (int g = 0; g < 4; g++)
    {
        Texture t; t.id = texs[g]; t.type = "diffuse"; t.path = "<generated>";
        // every part shares the full vertex list of the first mesh (the model has a single mesh)
        Mesh part(src.vertices, idx[g], { t });
        const unsigned int detail[4] = { tex.plasticWhite, tex.fabricWhite, tex.fabricDark, tex.leatherBlack };
        part.detailTex = detail[g];      // a real photo texture (skin, cloth, leather) over the base color
        part.detailMix = 1.0f;
        part.detailScale = 1.5f;
        out->AddMesh(part);
    }

    // head measurements
    glm::vec3 hc(0.0f); int n = 0; float top = body.boundsMax.y;
    for (const Vertex& v : src.vertices)
        if ((v.position.y - y0) / H > 0.875f && std::fabs(v.position.x - cxm) < 0.15f * H) { hc += v.position; n++; }
    if (n == 0) return out;
    hc /= (float)n;
    float R = 0.0f;
    for (const Vertex& v : src.vertices)
        if ((v.position.y - y0) / H > 0.875f && std::fabs(v.position.x - cxm) < 0.15f * H)
            R = std::max(R, glm::length(glm::vec2(v.position.x - hc.x, v.position.z - hc.z)));

    float headBottom = y0 + 0.855f * H;
    float eyeY = headBottom + 0.52f * (top - headBottom);
    // wild white hair: spikes up and tufts at the sides
    for (int i = 0; i < 9; i++)
    {
        float a = 6.2831853f * i / 9.0f;
        glm::vec3 b(hc.x + std::cos(a) * R * 0.55f, top - R * 0.35f, hc.z + std::sin(a) * R * 0.55f);
        out->AddMesh(MakeCylinder(1, b, R * 0.30f, 0.0f, R * (0.9f + 0.5f * (i % 3 == 0)), 8, gPaint.hair));
    }
    out->AddMesh(MakeCylinder(1, glm::vec3(hc.x, top - R * 0.3f, hc.z), R * 0.35f, 0.0f, R * 1.5f, 8, gPaint.hair));
    for (int side = -1; side <= 1; side += 2)
    {
        out->AddMesh(MakeCylinder(0, glm::vec3(hc.x + side * R * 0.85f, hc.y + R * 0.1f, hc.z - R * 0.1f), R * 0.38f, 0.0f, side * R * 0.9f, 8, gPaint.hair));
        out->AddMesh(MakeCylinder(0, glm::vec3(hc.x + side * R * 0.80f, hc.y + R * 0.5f, hc.z - R * 0.2f), R * 0.30f, 0.0f, side * R * 0.8f, 8, gPaint.hair));
    }
    // goggles: a dark strap around the head and two glowing green lenses at the front (+z)
    out->AddMesh(MakeCylinder(1, glm::vec3(hc.x, eyeY - R * 0.08f, hc.z), R * 1.02f, R * 1.02f, R * 0.17f, 20, gPaint.black));
    for (int side = -1; side <= 1; side += 2)
    {
        glm::vec3 c(hc.x + side * R * 0.42f, eyeY, hc.z + R * 0.80f);
        out->AddMesh(MakeCylinder(2, c, R * 0.34f, R * 0.34f, R * 0.22f, 16, gPaint.black));
        out->AddMesh(MakeCylinder(2, c + glm::vec3(0, 0, R * 0.2f), R * 0.25f, R * 0.25f, R * 0.06f, 16, gPaint.white, glm::vec3(0.1f, 1.0f, 0.3f)));
    }
    for (Mesh& m : out->meshes) Texturize(m, tex);
    return out;
}

// ---------------------------------------------------------------------
// real textures on every material of an imported model
// ---------------------------------------------------------------------
static void ApplyMaterials(Model& m, const LabTextures& tex, bool paletteModel)
{
    if (paletteModel)
    {
        // Station Kit: the part colors come from a palette image; add a real painted-metal surface on top
        m.SetDetail({}, tex.metalIron, 0.9f, 0.9f);
    }
    else
    {
        // Space Kit: every material name gets its own real texture; its color tints the texture
        m.SetDetail({ { "metalDark", tex.metalIron },
                      { "metalRed",  tex.metalWhite },
                      { "metal",     tex.metalWhite },
                      { "rockDark",  tex.wall },
                      { "rock",      tex.wall },
                      { "dark",      tex.plasticBlack },
                      { "skin",      tex.plasticWhite },
                      { "bone",      tex.plasticWhite },
                      { "crystal",   tex.plasticWhite } },
                    tex.metalIron, 1.0f, 1.2f);
    }
}

static SceneObject* PushObject(Room& room, std::unique_ptr<SceneObject> o)
{
    o->phase = (float)room.objects.size() * 1.7f;
    room.objects.push_back(std::move(o));
    return room.objects.back().get();
}

// an imported model: Poly Haven ones (models/lab, models/human) already carry their own textures
static SceneObject* AddObject(Room& room, const LabTextures& tex, const std::string& file, const std::string& name,
                              glm::vec3 pos, float yawDeg, float height, bool label = true)
{
    auto o = std::make_unique<SceneObject>();
    o->name = name;
    o->model.reset(new Model(file));
    if (file.find("station") != std::string::npos)    ApplyMaterials(*o->model, tex, true);
    else if (file.find("space") != std::string::npos) ApplyMaterials(*o->model, tex, false);
    o->pos = pos;
    o->yawDeg = yawDeg;
    o->height = height;
    o->showLabel = label;
    return PushObject(room, std::move(o));
}

// an object built in code
static SceneObject* AddMade(Room& room, std::unique_ptr<Model> model, const std::string& name,
                            glm::vec3 pos, float yawDeg, float height, bool label = true)
{
    auto o = std::make_unique<SceneObject>();
    o->name = name;
    o->model = std::move(model);
    o->pos = pos;
    o->yawDeg = yawDeg;
    o->height = height;
    o->showLabel = label;
    return PushObject(room, std::move(o));
}

static void MakeInteractive(SceneObject* o, InteractionType type, const std::string& label,
                            float range, glm::vec3 camDir)
{
    o->interactive = true;
    o->interaction.type = type;
    o->interaction.label = label;
    o->interaction.range = range;
    o->interaction.camDir = glm::normalize(camDir);
}

static void BuildShell(Room& room, const LabTextures& tex, unsigned int floorTex, float floorUv,
                       unsigned int wallTex, float wallUv)
{
    glm::vec3 size = room.maxB - room.minB;
    glm::vec3 c = (room.minB + room.maxB) * 0.5f;
    float H = room.wallHeight, T = 0.3f;

    room.floor.reset(new Mesh(MakeBox(glm::vec3(c.x, -0.1f, c.z), glm::vec3(size.x, 0.2f, size.z), floorTex, floorUv)));
    room.ceiling.reset(new Mesh(MakeBox(glm::vec3(c.x, H + 0.1f, c.z), glm::vec3(size.x + 2 * T, 0.2f, size.z + 2 * T), tex.metalBlack, 0.4f)));

    // walls
    room.walls.push_back({ MakeBox(glm::vec3(c.x, H * 0.5f, room.minB.z - T * 0.5f), glm::vec3(size.x + 2 * T, H, T), wallTex, wallUv), 0 });
    room.walls.push_back({ MakeBox(glm::vec3(c.x, H * 0.5f, room.maxB.z + T * 0.5f), glm::vec3(size.x + 2 * T, H, T), wallTex, wallUv), 1 });
    room.walls.push_back({ MakeBox(glm::vec3(room.minB.x - T * 0.5f, H * 0.5f, c.z), glm::vec3(T, H, size.z), wallTex, wallUv), 2 });
    room.walls.push_back({ MakeBox(glm::vec3(room.maxB.x + T * 0.5f, H * 0.5f, c.z), glm::vec3(T, H, size.z), wallTex, wallUv), 3 });

    // dark metal skirting along the bottom and a rail at 1 m, so the walls are not one flat slab
    const float yRail[2] = { 0.10f, 1.05f };
    const float hRail[2] = { 0.20f, 0.08f };
    for (int k = 0; k < 2; k++)
    {
        room.walls.push_back({ MakeBox(glm::vec3(c.x, yRail[k], room.minB.z + 0.04f), glm::vec3(size.x, hRail[k], 0.08f), tex.metalBlack, 0.8f), 0 });
        room.walls.push_back({ MakeBox(glm::vec3(c.x, yRail[k], room.maxB.z - 0.04f), glm::vec3(size.x, hRail[k], 0.08f), tex.metalBlack, 0.8f), 1 });
        room.walls.push_back({ MakeBox(glm::vec3(room.minB.x + 0.04f, yRail[k], c.z), glm::vec3(0.08f, hRail[k], size.z), tex.metalBlack, 0.8f), 2 });
        room.walls.push_back({ MakeBox(glm::vec3(room.maxB.x - 0.04f, yRail[k], c.z), glm::vec3(0.08f, hRail[k], size.z), tex.metalBlack, 0.8f), 3 });
    }

    // exposed pipes along the ceiling: they touch the ceiling and run wall to wall
    for (int i = 0; i < 3; i++)
    {
        float rr = 0.09f + 0.03f * i;
        float zs[3] = { room.minB.z + 0.5f, room.minB.z + 0.95f, room.maxB.z - 0.5f };
        room.lamps.push_back({ MakeCylinder(0, glm::vec3(room.minB.x, H - rr - 0.01f, zs[i]), rr, rr,
                                            size.x, 14, i == 1 ? gPaint.copper : tex.metalIron), glm::vec3(0.0f) });
    }
    room.lamps.push_back({ MakeBox(glm::vec3(c.x, H - 0.20f, room.maxB.z - 2.0f), glm::vec3(size.x * 0.8f, 0.4f, 0.55f), tex.metalBlack, 0.7f), glm::vec3(0.0f) });
}


// a pipe that goes from the floor to the ceiling at a wall, with flanges, and a branch along the back wall
static void AddWallPipe(Room& room, const LabTextures& tex, float x, float z, float branchLen)
{
    float H = room.wallHeight, r = 0.08f;
    room.decor.push_back(MakeCylinder(1, glm::vec3(x, 0.0f, z), r, r, H, 14, tex.metalIron));
    for (float y : { 0.25f, H - 0.35f })
        room.decor.push_back(MakeCylinder(1, glm::vec3(x, y, z), r * 1.5f, r * 1.5f, 0.07f, 14, tex.metalBlack));
    if (branchLen != 0.0f)   // a horizontal pipe that starts at the vertical one and is held by it
    {
        float x0 = branchLen > 0 ? x : x + branchLen;
        room.decor.push_back(MakeCylinder(0, glm::vec3(x0, 2.7f, z), r * 0.8f, r * 0.8f, std::fabs(branchLen), 12, tex.metalIron));
        room.decor.push_back(MakeCylinder(1, glm::vec3(x + branchLen, 2.7f - r, z), r * 0.8f, r * 0.8f, r * 2.0f, 12, tex.metalBlack));
    }
}

// a thick cable that lies on the floor between two points on the x axis
static void AddFloorCable(Room& room, float xa, float xb, float z)
{
    float x0 = std::min(xa, xb);
    room.decor.push_back(MakeCylinder(0, glm::vec3(x0, 0.045f, z), 0.045f, 0.045f, std::fabs(xb - xa), 10, gPaint.black));
}

// a jagged lightning bolt made of short straight pieces
static void AddBolt(Room& room, glm::vec3 a, glm::vec3 b, int seed)
{
    const int N = 8;
    glm::vec3 pts[N + 1];
    for (int i = 0; i <= N; i++)
    {
        pts[i] = glm::mix(a, b, i / (float)N);
        if (i > 0 && i < N)
            pts[i] += 0.7f * glm::vec3(HashNoise(seed * 17 + i, 1) - 0.5f, 0.6f * (HashNoise(seed * 17 + i, 2) - 0.5f), HashNoise(seed * 17 + i, 3) - 0.5f);
    }
    for (int i = 0; i < N; i++)
    {
        glm::vec3 cur = pts[i];
        const int order[3] = { 1, 0, 2 };
        for (int k = 0; k < 3; k++)
        {
            int ax = order[k];
            glm::vec3 next = cur;
            next[ax] = pts[i + 1][ax];
            float len = std::fabs(next[ax] - cur[ax]);
            if (len > 0.001f)
                room.decor.push_back(MakeCylinder(ax, glm::min(cur, next), 0.014f, 0.014f, len, 6, gPaint.white, glm::vec3(0.75f, 0.9f, 1.0f)));
            cur = next;
        }
    }
}

// a tall gothic window in the back wall, glowing storm-blue
static void AddWindow(Room& room, const LabTextures& tex, float x)
{
    float z = room.minB.z + 0.06f, w = 1.2f, h = 2.0f, yc = 2.1f;
    room.decor.push_back(GlowBox(glm::vec3(x, yc, z), glm::vec3(w, h, 0.04f), gPaint.white, glm::vec3(0.25f, 0.35f, 0.8f)));
    room.decor.push_back(MakeBox(glm::vec3(x, yc + h * 0.5f, z + 0.03f), glm::vec3(w + 0.3f, 0.15f, 0.12f), tex.metalBlack, 1.0f));
    room.decor.push_back(MakeBox(glm::vec3(x, yc - h * 0.5f, z + 0.03f), glm::vec3(w + 0.3f, 0.15f, 0.12f), tex.metalBlack, 1.0f));
    for (int sd = -1; sd <= 1; sd += 2)
        room.decor.push_back(MakeBox(glm::vec3(x + sd * w * 0.5f, yc, z + 0.03f), glm::vec3(0.15f, h, 0.12f), tex.metalBlack, 1.0f));
    room.decor.push_back(MakeBox(glm::vec3(x, yc, z + 0.03f), glm::vec3(0.08f, h, 0.08f), tex.metalBlack, 1.0f));
    room.decor.push_back(MakeBox(glm::vec3(x, yc + 0.2f, z + 0.03f), glm::vec3(w, 0.08f, 0.08f), tex.metalBlack, 1.0f));
}

// turns a part around the z axis (used to prop the creature up on the table)
static Mesh Tilt(const Mesh& src, glm::vec3 pivot, float deg)
{
    glm::mat3 R = glm::mat3(glm::rotate(glm::mat4(1.0f), glm::radians(deg), glm::vec3(0, 0, 1)));
    std::vector<Vertex> V = src.vertices;
    for (Vertex& v : V) { v.position = pivot + R * (v.position - pivot); v.normal = R * v.normal; }
    Mesh m(V, src.indices, src.textures);
    m.glow = src.glow;
    return m;
}

// flattens a part vertically around a height (a round tube becomes a body-like oval lying on the bed)
static Mesh SquashY(const Mesh& src, float centerY, float k)
{
    std::vector<Vertex> V = src.vertices;
    for (Vertex& v : V)
    {
        v.position.y = centerY + (v.position.y - centerY) * k;
        v.normal = glm::normalize(glm::vec3(v.normal.x, v.normal.y / k, v.normal.z));
    }
    Mesh m(V, src.indices, src.textures);
    m.glow = src.glow;
    return m;
}

// the creature: a man-sized body lying on his back (head at -x, face up), about 1.75 m long and
// 0.5 m wide so he fits on the bed. Green skin, stitched forehead, neck bolts, dark coat and trousers.
// The lowest point of the model is y = 0.
static std::unique_ptr<Model> MakeCreature(const LabTextures& tex)
{
    std::vector<Mesh> m;
    Paints& P = gPaint;
    // head: a sphere whose top is the face; eyes, nose and mouth sit on the sphere's surface
    const float hx = -0.77f, hr = 0.115f, hy = 0.125f;
    auto surf = [&](float dx) { return hy + std::sqrt(hr * hr - dx * dx); };
    m.push_back(MakeSphere(glm::vec3(hx, hy, 0), hr, 16, P.monster));
    m.push_back(MakeBox(glm::vec3(hx - 0.085f, hy + 0.05f, 0), glm::vec3(0.07f, 0.12f, 0.22f), P.black, 1.0f));      // black hair (top of the head)
    m.push_back(MakeBox(glm::vec3(hx - 0.045f, surf(-0.045f) + 0.004f, 0), glm::vec3(0.05f, 0.022f, 0.21f), P.black, 1.0f)); // hairline
    m.push_back(MakeBox(glm::vec3(hx - 0.025f, surf(-0.025f) + 0.003f, 0), glm::vec3(0.03f, 0.02f, 0.2f), P.black, 1.0f));   // heavy brow
    for (int sd = -1; sd <= 1; sd += 2)
        m.push_back(MakeBox(glm::vec3(hx + 0.012f, surf(0.012f) + 0.002f, sd * 0.042f), glm::vec3(0.03f, 0.012f, 0.04f), P.black, 1.0f)); // eyes
    m.push_back(MakeBox(glm::vec3(hx + 0.04f, surf(0.04f) + 0.012f, 0), glm::vec3(0.035f, 0.03f, 0.03f), P.monster, 1.0f));    // nose
    m.push_back(MakeBox(glm::vec3(hx + 0.075f, surf(0.075f) + 0.002f, 0), glm::vec3(0.012f, 0.01f, 0.085f), P.black, 1.0f));   // mouth
    m.push_back(MakeBox(glm::vec3(hx - 0.01f, surf(-0.01f) + 0.004f, 0.075f), glm::vec3(0.07f, 0.008f, 0.012f), P.black, 1.0f)); // forehead scar
    // neck and bolts
    m.push_back(MakeCylinder(0, glm::vec3(-0.70f, 0.09f, 0), 0.05f, 0.05f, 0.10f, 12, P.monster));
    for (int sd = -1; sd <= 1; sd += 2)
        m.push_back(MakeCylinder(2, glm::vec3(-0.65f, 0.095f, sd > 0 ? 0.04f : -0.10f), 0.022f, 0.022f, 0.06f, 8, tex.metalIron));
    // torso: coat over chest and belly, flattened into an oval; trousers from the hips
    m.push_back(SquashY(MakeCylinder(0, glm::vec3(-0.62f, 0.13f, 0), 0.19f, 0.16f, 0.42f, 20, P.rags), 0.13f, 0.62f));
    m.push_back(SquashY(MakeCylinder(0, glm::vec3(-0.20f, 0.12f, 0), 0.16f, 0.15f, 0.22f, 20, P.trousers), 0.12f, 0.66f));
    for (int sd = -1; sd <= 1; sd += 2)
    {
        m.push_back(MakeSphere(glm::vec3(-0.58f, 0.07f, sd * 0.19f), 0.065f, 10, P.rags));                              // shoulders
        m.push_back(MakeCylinder(0, glm::vec3(-0.58f, 0.058f, sd * 0.24f), 0.052f, 0.045f, 0.28f, 12, P.rags));       // upper arm
        m.push_back(MakeCylinder(0, glm::vec3(-0.30f, 0.05f, sd * 0.25f), 0.045f, 0.040f, 0.28f, 12, P.rags));        // forearm
        m.push_back(MakeSphere(glm::vec3(0.0f, 0.045f, sd * 0.25f), 0.048f, 10, P.monster));                           // hand
        m.push_back(MakeCylinder(0, glm::vec3(-0.02f, 0.08f, sd * 0.085f), 0.082f, 0.066f, 0.40f, 14, P.trousers));  // thigh
        m.push_back(MakeCylinder(0, glm::vec3(0.37f, 0.066f, sd * 0.085f), 0.066f, 0.052f, 0.34f, 14, P.trousers));   // shin
        m.push_back(MakeBox(glm::vec3(0.78f, 0.05f, sd * 0.085f), glm::vec3(0.19f, 0.10f, 0.10f), tex.leatherBlack, 1.0f)); // boot
    }
    return ModelFrom(m, tex);
}

// a blanket draped over the creature's legs: a soft surface that follows the shape of the body underneath,
// hangs down over the sides of the bed and leaves the chest and head free. It lies along z (feet at +z).
static std::unique_ptr<Model> MakeBlanket(const LabTextures& tex)
{
    const int NX = 36, NZ = 30;
    const float W = 0.66f, L = 1.25f, drop = 0.22f;
    auto bump = [](float d, float w) { return d < w ? 0.5f * (1.0f + std::cos(3.14159265f * d / w)) : 0.0f; };
    auto height = [&](float x, float z)      // z: 0 at the waist, 1 at the feet
    {
        float leg   = (0.17f - 0.05f * z) * std::max(bump(std::fabs(x - 0.085f), 0.16f), bump(std::fabs(x + 0.085f), 0.16f));
        float hips  = 0.245f * std::sqrt(std::max(0.0f, 1.0f - (x / 0.21f) * (x / 0.21f))) * (1.0f - Smooth((z - 0.12f) / 0.26f));   // rounded over the hips
        float arm   = 0.135f * bump(std::fabs(std::fabs(x) - 0.25f), 0.12f) * (1.0f - Smooth((z - 0.34f) / 0.10f));   // over his forearms and hands
        float h = 0.075f + std::max(std::max(leg, hips), arm);
        h += 0.006f * std::sin(x * 17.0f + z * 6.0f) + 0.005f * std::sin(x * 7.0f - z * 13.0f);       // soft wrinkles
        h -= drop * Smooth((std::fabs(x) - 0.45f) / (W - 0.45f));                                      // hangs over the bed sides
        h += 0.02f * Smooth((z - 0.85f) / 0.15f);                                                       // rises a little over his boots
        return h;
    };
    std::vector<Vertex> V;
    std::vector<unsigned int> I;
    for (int j = 0; j <= NZ; j++)
        for (int i = 0; i <= NX; i++)
        {
            float x = -W + 2.0f * W * i / NX, z = (float)j / NZ, e = 0.004f;
            Vertex v;
            v.position  = glm::vec3(x, height(x, z) + drop, (z - 0.5f) * L);
            float dx = height(x + e, z) - height(x - e, z), dz = (height(x, z + e / L) - height(x, z - e / L)) * L / (2.0f * e) * 0.0f;
            dz = (height(x, std::min(1.0f, z + 0.01f)) - height(x, std::max(0.0f, z - 0.01f))) / (0.02f * L);
            v.normal    = glm::normalize(glm::vec3(-dx / (2.0f * e), 1.0f, -dz));
            v.texCoords = glm::vec2(x * 2.0f, z * L * 2.0f);
            V.push_back(v);
        }
    for (int j = 0; j < NZ; j++)
        for (int i = 0; i < NX; i++)
        {
            unsigned int a = j * (NX + 1) + i, b = a + 1, c = a + NX + 1, d = c + 1;
            I.insert(I.end(), { a, c, b, b, c, d });
        }
    Texture t; t.id = gPaint.blanket; t.type = "diffuse"; t.path = "<generated>";
    static unsigned int matte = MakeSolidTexture(6, 6, 6);   // cloth does not shine
    Texture sp; sp.id = matte; sp.type = "specular"; sp.path = "<generated>";
    std::vector<Mesh> m;
    m.push_back(Mesh(V, I, { t, sp }));
    std::unique_ptr<Model> blanketModel = ModelFrom(m, tex);
    for (Mesh& part : blanketModel->meshes) part.detailScale = 5.0f;   // a visible woven-cloth grain
    return blanketModel;
}

// a door in the right wall: the doorway behind it is a lit passage, so opening it shows where it leads
static SceneObject* AddDoor(Room& room, const LabTextures& tex, const std::string& file, const std::string& name, float z, float height,
                            int leadsTo, const std::string& label, glm::vec3 passageGlow)
{
    SceneObject* d = AddObject(room, tex, std::string(kStation) + file, name, { room.maxB.x - 0.3f, 0.0f, z }, 90.0f, height);
    // dark wood: a dark brown base color under the real wood photo texture
    static unsigned int darkBrown = MakeSolidTexture(105, 70, 48);
    for (Mesh& mesh : d->model->meshes)
    {
        mesh.textures.clear();
        Texture t; t.id = darkBrown; t.type = "diffuse"; t.path = "<dark wood>";
        mesh.textures.push_back(t);
    }
    d->model->SetDetail({}, tex.wood, 1.0f, 0.9f);
    float w = (d->model->boundsMax.x - d->model->boundsMin.x) * height / (d->model->boundsMax.y - d->model->boundsMin.y);
    float x = room.maxB.x;
    room.decor.push_back(GlowBox(glm::vec3(x - 0.03f, height * 0.5f, z), glm::vec3(0.05f, height, w), gPaint.black, passageGlow));
    room.decor.push_back(MakeBox(glm::vec3(x - 0.1f, height + 0.06f, z), glm::vec3(0.2f, 0.12f, w + 0.3f), tex.metalBlack, 1.0f));
    for (int sd = -1; sd <= 1; sd += 2)
        room.decor.push_back(MakeBox(glm::vec3(x - 0.1f, height * 0.5f, z + sd * (w * 0.5f + 0.07f)), glm::vec3(0.2f, height, 0.14f), tex.metalBlack, 1.0f));
    MakeInteractive(d, INTERACT_SWING, label, 3.2f, glm::vec3(-1.8f, 0.1f, 0.5f));
    d->interaction.duration = 4.0f;
    d->leadsTo = leadsTo;
    return d;
}

// a hanging industrial lamp: chain, black shade, glowing bulb; point light i sits underneath
static void AddHangingLamp(Room& room, const LabTextures& tex, glm::vec3 p, glm::vec3 color)
{
    float top = room.wallHeight;
    room.lamps.push_back({ MakeCylinder(1, glm::vec3(p.x, p.y + 0.35f, p.z), 0.012f, 0.012f, top - p.y - 0.35f, 6, tex.metalBlack), glm::vec3(0.0f) });
    room.lamps.push_back({ MakeCylinder(1, glm::vec3(p.x, p.y, p.z), 0.45f, 0.10f, 0.35f, 20, tex.metalBlack), glm::vec3(0.0f) });
    room.lamps.push_back({ MakeCylinder(1, glm::vec3(p.x, p.y - 0.03f, p.z), 0.30f, 0.30f, 0.04f, 20, gPaint.white), color * 0.9f });
}

// a panel of switches and blinking-style colored lights on a wall (back wall: dz = -1)
static void AddControlPanel(Room& room, const LabTextures& tex, glm::vec3 c, bool onXWall, float sign)
{
    glm::vec3 size = onXWall ? glm::vec3(0.12f, 1.2f, 2.0f) : glm::vec3(2.0f, 1.2f, 0.12f);
    room.decor.push_back(MakeBox(c, size, tex.metalBlack, 0.8f));
    const glm::vec3 col[5] = { glm::vec3(0.1f, 1.0f, 0.3f), glm::vec3(1.0f, 0.15f, 0.1f), glm::vec3(0.2f, 0.5f, 1.0f),
                               glm::vec3(1.0f, 0.7f, 0.1f), glm::vec3(0.7f, 0.3f, 1.0f) };
    for (int r = 0; r < 4; r++)
        for (int k = 0; k < 7; k++)
        {
            float u = -0.8f + k * 0.27f, v = -0.42f + r * 0.28f;
            glm::vec3 p = onXWall ? c + glm::vec3(sign * 0.07f, v, u) : c + glm::vec3(u, v, sign * 0.07f);
            glm::vec3 s = onXWall ? glm::vec3(0.05f, 0.1f, 0.1f) : glm::vec3(0.1f, 0.1f, 0.05f);
            room.decor.push_back(GlowBox(p, s, gPaint.white, col[(r * 3 + k * 2) % 5] * 0.8f));
        }
}

// every part made in code gets a photo texture, too
// a ceiling spot fixture (a black can with a lens) and the wall switch that controls it
static void AddSpotFixture(Room& r, const LabTextures& tex)
{
    r.decor.push_back(MakeCylinder(1, glm::vec3(r.spotPos.x, r.wallHeight - 0.32f, r.spotPos.z), 0.20f, 0.20f, 0.32f, 20, tex.metalBlack));
    r.spotLens.reset(new Mesh(MakeCylinder(1, glm::vec3(r.spotPos.x, r.wallHeight - 0.35f, r.spotPos.z), 0.16f, 0.16f, 0.03f, 20, gPaint.white)));
    Texturize(*r.spotLens, tex);
}

static void MakeLightSwitch(SceneObject* o)
{
    o->interactive = true;
    o->spotSwitch = true;
    o->interaction.label = "TURN THE SPOTLIGHT OFF";
    o->interaction.range = 3.0f;
    o->interaction.maxAngleDeg = 60.0f;
}

static void FinishRoom(Room& r, const LabTextures& tex)
{
    AddSpotFixture(r, tex);
    for (Mesh& m : r.decor) Texturize(m, tex);
    for (Lamp& l : r.lamps) Texturize(l.mesh, tex);
}

// ---------------------------------------------------------------------
// Room 1 : the main lab (research zone and experiment zone)
// ---------------------------------------------------------------------
static void BuildRoom1(Room& r, const LabTextures& tex)
{
    r.name = "MAIN LAB";
    BuildShell(r, tex, tex.floorMetal, 0.35f, tex.brickGrey, 0.35f);

    std::string L = kLab;
    // workbench with the chemistry equipment
    AddObject(r, tex, L + "metal_office_desk/metal_office_desk.gltf", "WORKBENCH", { -4.6f, 0.0f, -5.0f }, 0.0f, 0.8f);
    AddObject(r, tex, L + "chemistry_set/chemistry_set.gltf", "CHEMISTRY SET", { -5.2f, 0.8f, -5.0f }, 0.0f, 0.45f);
    AddObject(r, tex, L + "bunsen_burner/bunsen_burner.gltf", "BUNSEN BURNER", { -4.5f, 0.8f, -4.8f }, 0.0f, 0.2f);
    AddObject(r, tex, L + "industrial_microscope/industrial_microscope.gltf", "MICROSCOPE", { -3.9f, 0.8f, -5.0f }, 200.0f, 0.5f);
    AddObject(r, tex, L + "metal_stool_01/metal_stool_01.gltf", "STOOL", { -4.6f, 0.0f, -3.9f }, 0.0f, 0.75f, false);

    // second table with the computer and the adjustable lamp
    AddObject(r, tex, L + "WoodenTable_03/WoodenTable_03.gltf", "RESEARCH DESK", { 3.8f, 0.0f, -5.0f }, 0.0f, 0.9f);
    AddObject(r, tex, L + "classic_laptop/classic_laptop.gltf", "COMPUTER", { 3.55f, 0.9f, -5.0f }, 0.0f, 0.35f);
    SceneObject* lamp =
    AddObject(r, tex, L + "desk_lamp_arm_01/desk_lamp_arm_01.gltf", "DESK LAMP", { 4.05f, 0.9f, -4.95f }, 0.0f, 0.6f);

    // the big machines
    AddMade(r, MakeTesla(tex, glm::vec3(0.6f, 0.35f, 1.0f)), "TESLA COIL", { -1.2f, 0.0f, -4.6f }, 0.0f, 2.4f);
    AddObject(r, tex, L + "drill_press_01/drill_press_01.gltf", "DRILL PRESS", { -7.2f, 0.0f, -4.4f }, 90.0f, 1.7f);
    AddMade(r, MakeTank(tex, 0.42f, 1.5f, glm::vec3(0.2f, 1.0f, 0.35f)), "SERUM TANK", { 1.0f, 0.0f, -4.7f }, 0.0f, 1.9f);
    AddObject(r, tex, L + "old_military_compressor/old_military_compressor.gltf", "AIR COMPRESSOR", { -7.2f, 0.0f, 1.2f }, 90.0f, 1.3f);
    SceneObject* gen =
    AddObject(r, tex, L + "portable_generator/portable_generator.gltf", "POWER GENERATOR", { 6.0f, 0.0f, -4.4f }, 0.0f, 0.9f);

    // storage and equipment around the room
    AddObject(r, tex, L + "GothicCabinet_01/GothicCabinet_01.gltf", "CHEMICAL CABINET", { -7.4f, 0.0f, -1.0f }, 90.0f, 2.1f);
    AddObject(r, tex, L + "worn_metal_rack/worn_metal_rack.gltf", "SHELF", { -7.5f, 0.0f, 3.0f }, 90.0f, 1.9f);
    AddWallPipe(r, tex, -7.7f, -5.7f, 2.5f);
    AddWallPipe(r, tex, -7.4f, -5.7f, 0.0f);
    AddWallPipe(r, tex, 7.6f, -5.7f, -3.0f);
    AddObject(r, tex, L + "power_box_01/power_box_01.gltf", "POWER BOX", { 6.3f, 1.3f, -5.9f }, 0.0f, 0.5f);
    AddObject(r, tex, L + "korean_fire_extinguisher_01/korean_fire_extinguisher_01.gltf", "FIRE EXTINGUISHER", { 7.4f, 0.0f, -5.5f }, 0.0f, 0.7f);
    AddObject(r, tex, L + "metal_tool_chest/metal_tool_chest.gltf", "TOOL CHEST", { 6.8f, 0.0f, 3.9f }, -90.0f, 0.55f);
    SceneObject* barrel =
    AddObject(r, tex, L + "Barrel_01/Barrel_01.gltf", "CHEMICAL BARREL", { 6.6f, 0.0f, 2.4f }, 0.0f, 0.9f);
    AddObject(r, tex, L + "WetFloorSign_01/WetFloorSign_01.gltf", "WARNING SIGN", { -1.2f, 0.0f, 1.2f }, 25.0f, 0.65f);
    AddDoor(r, tex, "door-single.obj", "DOOR TO FRANKENSTEIN LAB", 0.0f, 2.3f, 1, "OPEN THE DOOR TO THE FRANKENSTEIN LAB", glm::vec3(0.25f, 0.35f, 0.7f));
    AddControlPanel(r, tex, glm::vec3(1.9f, 1.7f, -5.93f), false, 1.0f);

    // 1) the door : rotation on its hinge (set in AddDoor)
    // 2) desk lamp : the light turns on, then the lamp is off again
    MakeInteractive(lamp, INTERACT_TOGGLE, "TURN THE LAMP ON", 3.0f, glm::vec3(0, 0.3f, 1));
    lamp->interaction.duration = 4.0f;
    lamp->lightIndex = 3;
    // 3) generator : it vibrates while running
    MakeInteractive(gen, INTERACT_SHAKE, "START THE GENERATOR", 3.2f, glm::vec3(-0.4f, 0, 1));
    gen->interaction.duration = 4.0f;
    // 4) chemical barrel : color change
    MakeInteractive(barrel, INTERACT_TINT, "MIX THE CHEMICALS", 3.0f, glm::vec3(-0.6f, 0.2f, 1));
    barrel->interaction.tints = { glm::vec3(0.4f, 1.8f, 0.5f), glm::vec3(0.5f, 0.7f, 2.0f), glm::vec3(1.9f, 0.5f, 1.6f) };

    // a wall switch: the room's spotlight stays on or off
    MakeLightSwitch(AddObject(r, tex, L + "utility_box_01/utility_box_01.gltf", "LIGHT SWITCH", { -6.3f, 1.3f, -5.9f }, 0.0f, 0.4f));
    r.spotPos = glm::vec3(0.0f, 3.3f, -1.0f);
    r.spotDir = glm::normalize(glm::vec3(0.0f, -2.8f, 0.3f));

    r.playerStart = glm::vec3(0.0f, 0.0f, 4.5f);
    r.arrivePos = glm::vec3(5.8f, 0.0f, 0.0f);
    r.dirColor = glm::vec3(0.18f, 0.22f, 0.40f);
    r.pointLights[0] = { glm::vec3( 1.0f, 1.6f, -4.0f), glm::vec3(0.20f, 1.00f, 0.35f) };  // serum tank glow (green)
    r.pointLights[1] = { glm::vec3(-4.6f, 2.9f, -3.9f), glm::vec3(1.00f, 0.80f, 0.50f) };  // lamp over the workbench
    r.pointLights[2] = { glm::vec3(-1.2f, 2.6f, -4.0f), glm::vec3(0.55f, 0.30f, 1.00f) };  // Tesla coil (purple)
    r.pointLights[3] = { glm::vec3( 4.05f, 1.6f, -4.4f), glm::vec3(1.00f, 0.85f, 0.55f) };  // the desk lamp
    AddHangingLamp(r, tex, r.pointLights[1].pos, glm::vec3(1.0f, 0.8f, 0.5f));
    FinishRoom(r, tex);
}

// ---------------------------------------------------------------------
// Room 2 : Frankenstein's laboratory
// ---------------------------------------------------------------------
static void BuildRoom2(Room& r, const LabTextures& tex)
{
    r.name = "FRANKENSTEIN LAB";
    r.stormy = true;
    BuildShell(r, tex, tex.floorTiles, 0.5f, tex.wall, 0.3f);

    std::string S = kStation, L = kLab;
    // the creature on the old bed, between two Tesla coils
    AddObject(r, tex, L + "GothicBed_01/GothicBed_01.gltf", "OLD BED", { 0.0f, 0.0f, -3.9f }, 0.0f, 1.5f);
    {
        std::unique_ptr<Model> cm = MakeCreature(tex);
        float h = cm->boundsMax.y - cm->boundsMin.y;
        AddMade(r, std::move(cm), "THE CREATURE", { 0.0f, 0.55f, -3.9f }, -90.0f, h);
    }
    SceneObject* blanket = nullptr;
    {
        std::unique_ptr<Model> bm = MakeBlanket(tex);
        float bh = bm->boundsMax.y - bm->boundsMin.y, by = 0.55f + bm->boundsMin.y - 0.22f;   // the cloth's flat part sits on the mattress
        blanket = AddMade(r, std::move(bm), "BLANKET", { 0.0f, by, -3.62f }, 0.0f, bh);
    }
    AddMade(r, MakeTesla(tex, glm::vec3(0.45f, 0.7f, 1.0f)), "TESLA COIL", { -3.2f, 0.0f, -4.6f }, 0.0f, 2.6f);
    AddObject(r, tex, L + "vintage_spacecraft_instrument/vintage_spacecraft_instrument.gltf", "LIFE SIGNAL MACHINE", { 1.8f, 1.0f, -5.7f }, 0.0f, 0.8f);
    AddObject(r, tex, L + "steel_frame_shelves_01/steel_frame_shelves_01.gltf", "METAL SHELVES", { 3.2f, 0.0f, -4.9f }, 0.0f, 2.0f);
    AddWindow(r, tex, 0.0f);
    AddWindow(r, tex, -5.2f);
    AddWindow(r, tex, 5.2f);
    AddMade(r, MakeTank(tex, 0.5f, 1.7f, glm::vec3(0.2f, 1.0f, 0.35f)), "LIFE ESSENCE TANK", { 5.2f, 0.0f, -4.0f }, 0.0f, 2.2f);
    AddObject(r, tex, L + "portable_welding_cart/portable_welding_cart.gltf", "GAS CART", { 7.0f, 0.0f, -3.1f }, -60.0f, 1.2f);
    AddObject(r, tex, L + "gothic_statue/gothic_statue.gltf", "GOTHIC STATUE", { 6.9f, 0.0f, -5.0f }, -30.0f, 1.5f);
    AddWallPipe(r, tex, -7.7f, -5.7f, 3.0f);
    AddWallPipe(r, tex, 7.6f, -5.7f, -3.0f);

    // the scientist's corner: commode with a lantern and a bust, a mirror, the workbench with instruments
    AddObject(r, tex, L + "GothicCommode_01/GothicCommode_01.gltf", "COMMODE", { -6.6f, 0.0f, -5.1f }, 0.0f, 1.0f);
    SceneObject* lantern =
    AddObject(r, tex, L + "Lantern_01/Lantern_01.gltf", "LANTERN", { -6.85f, 1.0f, -5.1f }, 0.0f, 0.45f);
    AddObject(r, tex, L + "marble_bust_01/marble_bust_01.gltf", "MARBLE BUST", { -6.4f, 1.0f, -5.1f }, 0.0f, 0.45f);
    AddObject(r, tex, L + "ornate_mirror_01/ornate_mirror_01.gltf", "MIRROR", { -7.93f, 1.5f, -2.8f }, 90.0f, 1.0f);
    AddObject(r, tex, L + "WoodenTable_01/WoodenTable_01.gltf", "WORKBENCH", { -7.0f, 0.0f, 1.0f }, 90.0f, 0.75f);
    AddObject(r, tex, L + "vintage_microscope/vintage_microscope.gltf", "OLD MICROSCOPE", { -7.0f, 0.75f, 0.1f }, 90.0f, 0.4f);
    AddObject(r, tex, L + "circuit_board/circuit_board.gltf", "CIRCUIT BOARD", { -6.8f, 0.75f, 0.7f }, 90.0f, 0.04f, false);
    AddObject(r, tex, L + "magnifying_glass_01/magnifying_glass_01.gltf", "MAGNIFIER", { -6.6f, 0.75f, 1.2f }, 0.0f, 0.3f, false);
    AddObject(r, tex, L + "vintage_radio_transceiver/vintage_radio_transceiver.gltf", "SIGNAL RADIO", { -7.0f, 0.75f, 1.7f }, 90.0f, 0.4f);
    SceneObject* clock =
    AddObject(r, tex, L + "alarm_clock_01/alarm_clock_01.gltf", "ALARM CLOCK", { -6.7f, 0.75f, 2.1f }, 90.0f, 0.2f);
    if (clock->model->meshes.size() > 1)   // the glass cover is drawn opaque and hides the clock face
        clock->model->meshes.erase(clock->model->meshes.begin() + 1);
    SceneObject* cart =
    AddObject(r, tex, L + "industrial_storage_cart/industrial_storage_cart.gltf", "STORAGE CART", { 5.0f, 0.0f, 2.4f }, 0.0f, 1.1f);
    AddDoor(r, tex, "door-double.obj", "DOOR TO MAIN LAB", -1.5f, 2.3f, 0, "OPEN THE DOOR TO THE MAIN LAB", glm::vec3(0.45f, 0.4f, 0.3f));

    // 1) the door : rotation on its hinge, leads back to the main lab (set in AddDoor)
    // 2) storage cart : it rolls sideways (translation) and rolls back
    MakeInteractive(cart, INTERACT_SLIDE, "ROLL THE CART", 3.4f, glm::vec3(0.5f, 0.6f, 1.6f));
    cart->interaction.camDir *= 1.9f;   // stand further back so the whole cart stays in view
    cart->interaction.slideAxis = glm::vec3(-1, 0, 0);
    cart->interaction.slideDist = 1.5f;
    cart->interaction.duration = 4.0f;
    // 5) blanket : pushed down to the creature's feet (it bunches up there), then pulled back up
    MakeInteractive(blanket, INTERACT_SLIDE, "PUSH THE BLANKET TO HIS FEET", 3.4f, glm::vec3(0.4f, 1.0f, 0.7f));
    blanket->interaction.slideDist = 0.0f;
    blanket->interaction.squashZ = 0.7f;
    blanket->interaction.duration = 5.0f;
    blanket->interaction.camDir *= 1.5f;
    // 3) lantern : the light turns on, then it is off again
    MakeInteractive(lantern, INTERACT_TOGGLE, "LIGHT THE LANTERN", 3.0f, glm::vec3(0.3f, 0.3f, 1));
    lantern->interaction.duration = 4.0f;
    lantern->lightIndex = 1;
    // 4) alarm clock : it rings, so it vibrates
    MakeInteractive(clock, INTERACT_SHAKE, "RING THE ALARM CLOCK", 3.0f, glm::vec3(1, 0.4f, 0.4f));
    clock->interaction.duration = 3.0f;

    MakeLightSwitch(AddObject(r, tex, L + "fire_alarm/fire_alarm.gltf", "LIGHT SWITCH", { -1.9f, 1.4f, -5.9f }, 0.0f, 0.3f));
    r.spotPos = glm::vec3(0.0f, 3.3f, -1.2f);
    r.spotDir = glm::normalize(glm::vec3(0.0f, -2.7f, -2.7f));
    r.spotColor = glm::vec3(0.75f, 0.85f, 1.0f);

    r.playerStart = glm::vec3(0.0f, 0.0f, 4.5f);
    r.arrivePos = glm::vec3(5.8f, 0.0f, -1.5f);
    r.dirColor = glm::vec3(0.15f, 0.20f, 0.38f);
    r.pointLights[0] = { glm::vec3( 0.0f, 2.2f, -3.2f), glm::vec3(0.45f, 0.65f, 1.00f) };  // lightning over the bed
    r.pointLights[1] = { glm::vec3(-6.8f, 1.5f, -4.7f), glm::vec3(1.00f, 0.60f, 0.25f) };  // the lantern (amber)
    r.pointLights[2] = { glm::vec3( 5.2f, 1.6f, -3.4f), glm::vec3(0.20f, 1.00f, 0.35f) };  // tank (green)
    r.pointLights[3] = { glm::vec3( 0.0f, 2.9f,  2.0f), glm::vec3(0.50f, 0.60f, 0.90f) };  // cold hall light
    AddHangingLamp(r, tex, r.pointLights[3].pos, glm::vec3(0.6f, 0.7f, 1.0f));
    FinishRoom(r, tex);
}
