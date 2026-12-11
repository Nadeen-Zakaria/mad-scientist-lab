// =====================================================================
//  DMET502 - Project 2 : 3D World Navigation       "Mad Scientist Lab"
//  Two rooms of imported models, a player with first/third-person
//  cameras, Top/Front/Side views, 3 light types, interactions and a
//  horror effect. Lighting shader = the lab's 6_multiple_lights shader.
//
//  KEYS
//    W/A/S/D  move            Arrows  turn / look
//    E        interact        1 Top   2 Front   3 Side   4 Perspective (1st/3rd person)
//    5 / 6    go to room 1 / 2        H  horror effect
//    F        flashlight      Z / X   light intensity down / up
// =====================================================================
#define _CRT_SECURE_NO_WARNINGS   // the project has SDL checks on; this lets the debug screenshot use fopen
#include <filesystem>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "shader.h"
#include "camera.h"
#include "Model.h"
#include "Scene.h"
#include "Views.h"
#include "Hud.h"
#include "Audio.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

// ---------------------------------------------------------------------
// settings and game state
// ---------------------------------------------------------------------
int gWidth  = 1280;
int gHeight = 720;

Camera      camera(glm::vec3(0.0f, 1.6f, 4.5f));   // used as the player's aim (yaw / pitch)
OrbitCamera orbit;                                // third-person camera
glm::vec3   playerPos(0.0f, 0.0f, 4.5f);
SceneObject gPlayer;                              // the player's model (not part of a room)

const float kMoveSpeed   = 3.0f;    // units per second (time based)
const float kTurnSpeed   = 100.0f;  // degrees per second
const float kEyeHeight   = 1.6f;
const float kPlayerYawOffset = 0.0f; // if the astronaut model faces backwards, set 180

std::vector<std::unique_ptr<Room>> rooms;
int      gRoom = 0;
ViewMode gView = VIEW_PLAYER;
bool     gThirdPerson = false;
bool     gHorror = false;

// sound: footsteps while walking, a scream + rumble when horror turns on, then a heartbeat and creaks
Audio    gAudio;
Sound    sStepA, sStepB, sHorrorOn, sHorrorOff, sHeartbeat, sCreakLow, sCreakHigh, sWhoosh, sClick, sThud;
float    gBumpCooldown = 0.0f;
float    gStepDist = 0.0f;         // metres walked since the last footstep
bool     gStepFoot = false;
float    gBeatTimer = 0.0f, gCreakTimer = 4.0f;
float    gHorrorAmt = 0.0f;                       // fades 0 -> 1 so the effect eases in
bool     gLabels = true;                          // floating names above the objects
float    gIntensity = 1.0f;

// interaction in progress
SceneObject* gActive = nullptr;
glm::vec3    gStartEye(0.0f), gStartTarget(0.0f);

float deltaTime = 0.0f;
float lastFrame = 0.0f;

unsigned int gGraySpecular = 0;

// ---------------------------------------------------------------------
// shaders: the lab's lighting shader + real-texture projection, gamma and colour tint
// ---------------------------------------------------------------------
const char* lightingVS = R"(
#version 430 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;
out vec3 LocalPos;      // position in metres, in the object's own space (for the real-texture projection)
out vec3 LocalNormal;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform float uObjScale;   // the object's uniform scale, converts model units to metres

void main()
{
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = mat3(transpose(inverse(model))) * aNormal;
    TexCoords = aTexCoords;
    LocalPos = aPos * uObjScale;
    LocalNormal = aNormal;

    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";

const char* lightingFS = R"(
#version 430 core
out vec4 FragColor;

struct Material {
    sampler2D diffuse;
    sampler2D specular;
    float shininess;
};

struct DirLight {
    vec3 direction;

    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};

struct PointLight {
    vec3 position;

    float constant;
    float linear;
    float quadratic;

    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};

struct SpotLight {
    vec3 position;
    vec3 direction;
    float cutOff;
    float outerCutOff;

    float constant;
    float linear;
    float quadratic;

    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};

#define NR_POINT_LIGHTS 4

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;
in vec3 LocalPos;
in vec3 LocalNormal;

uniform sampler2D detailTex;   // real photo texture (unit 2), projected from 3 sides
uniform float detailMix;       // 0 = off
uniform float detailScale;     // repeats per metre
uniform vec3  tint;            // colour change (1,1,1 = none)
uniform vec3  emissive;        // glowing surfaces (lamp panels)
uniform vec3  meshGlow;        // glow of this mesh only (glass jars, panel lights)
uniform float liquidMode;      // 1 = this mesh is a liquid: moving currents, bubbles, rim light
uniform float uTime;           // seconds, drives the liquid

float Hash(vec3 p)
{
    p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3));
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}
float Noise3(vec3 x)
{
    vec3 i = floor(x), f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(Hash(i), Hash(i + vec3(1,0,0)), f.x), mix(Hash(i + vec3(0,1,0)), Hash(i + vec3(1,1,0)), f.x), f.y),
               mix(mix(Hash(i + vec3(0,0,1)), Hash(i + vec3(1,0,1)), f.x), mix(Hash(i + vec3(0,1,1)), Hash(i + vec3(1,1,1)), f.x), f.y), f.z);
}
float Fbm(vec3 p)
{
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { v += a * Noise3(p); p = p * 2.03 + vec3(1.7, 9.2, 3.1); a *= 0.5; }
    return v;
}

vec3 albedo;                   // the surface colour for this pixel (linear)

// projects a texture along x, y and z and blends by the surface direction (works without UVs)
vec3 Triplanar(sampler2D t, vec3 p, vec3 n, float s)
{
    vec3 w = pow(abs(n), vec3(4.0));
    w /= (w.x + w.y + w.z);
    return texture(t, p.yz * s).rgb * w.x + texture(t, p.xz * s).rgb * w.y + texture(t, p.xy * s).rgb * w.z;
}

uniform vec3 viewPos;
uniform DirLight dirLight;
uniform PointLight pointLights[NR_POINT_LIGHTS];
uniform SpotLight spotLight;
uniform Material material;

// function prototypes
vec3 CalcDirLight(DirLight light, vec3 normal, vec3 viewDir);
vec3 CalcPointLight(PointLight light, vec3 normal, vec3 fragPos, vec3 viewDir);
vec3 CalcSpotLight(SpotLight light, vec3 normal, vec3 fragPos, vec3 viewDir);

void main()
{
    // properties
    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);

    // surface colour: the model's own colour/texture, multiplied with a real photo texture
    vec3 base = texture(material.diffuse, TexCoords).rgb;
    vec3 glowTex = vec3(1.0);   // the photo texture also shapes the light a glowing part gives off
    if (detailMix > 0.0)
    {
        vec3 d = Triplanar(detailTex, LocalPos, normalize(LocalNormal), detailScale);
        // the station-kit palette is very saturated: pull it toward grey so the photo texture shows
        float grey = dot(base, vec3(0.3, 0.59, 0.11));
        base = mix(vec3(grey), base, detailMix < 0.9 ? 0.25 : 0.75);
        base *= mix(vec3(1.0), d * 1.15, detailMix);
        glowTex = 0.45 + 0.65 * d;
    }
    vec3 liquidGlow = meshGlow;
    vec3 liquidAdd  = vec3(0.0);
    if (liquidMode > 1.5)
    {
        // plasma: bright filaments that crawl around the ball
        vec3 q = LocalPos;
        float a = Fbm(q * 5.0 + vec3(uTime * 0.9, -uTime * 0.7, uTime * 0.5));
        float b = Fbm(q * 9.0 + a * 2.5 + vec3(-uTime * 1.3, uTime * 0.8, 0.0));
        float fil = pow(1.0 - abs(b * 2.0 - 1.0), 4.0);                 // thin bright lines
        float fres = pow(1.0 - max(dot(norm, viewDir), 0.0), 2.0);
        liquidGlow = meshGlow * (0.45 + 0.5 * a);
        liquidAdd  = (vec3(0.85, 0.92, 1.0) * fil * 0.9 + meshGlow * fres * 0.6);
    }
    else if (liquidMode > 0.5)
    {
        // a liquid: slow currents, a darker deep bottom, rising bubbles and a bright glassy rim
        vec3 q = LocalPos;
        float h = clamp(q.y / 1.9, 0.0, 1.0);
        vec3 sw = vec3(sin(q.y * 3.0 + uTime * 0.7), 0.0, cos(q.y * 3.0 + uTime * 0.6)) * 0.35;
        float n1 = Fbm(q * 2.4 + sw + vec3(0.0, -uTime * 0.16, 0.0));
        float n2 = Fbm(q * 5.0 + vec3(uTime * 0.10, uTime * 0.22, 0.0) + n1 * 2.0);
        vec3 deep = meshGlow * vec3(0.25, 0.65, 0.65);
        vec3 lite = meshGlow * vec3(1.15, 1.05, 0.70);
        liquidGlow = mix(deep, lite, smoothstep(0.25, 0.8, n2)) * mix(0.35, 0.9, h);
        vec3 bp = vec3(q.x * 9.0, q.y * 7.0 - uTime * 1.5, q.z * 9.0);
        vec3 cell = floor(bp), f = fract(bp) - 0.5;
        float rnd = Hash(cell);
        vec3 off = (vec3(Hash(cell + 1.3), Hash(cell + 2.7), Hash(cell + 4.1)) - 0.5) * 0.45;
        float d = length(f - off);
        float rad = 0.09 + 0.13 * rnd;
        float on = step(0.6, rnd);
        float body = on * smoothstep(rad, rad * 0.5, d);
        float ring = on * smoothstep(rad * 0.55, rad, d) * smoothstep(rad + 0.04, rad, d);
        float fres = pow(1.0 - max(dot(norm, viewDir), 0.0), 2.2);
        liquidAdd = vec3(0.55, 0.85, 0.65) * (body * 0.30 + ring * 0.95) + liquidGlow * fres * 0.8;
        if (normalize(LocalNormal).y > 0.85) liquidGlow *= 1.0 + 0.5 * smoothstep(0.4, 0.9, Fbm(q * 9.0 + vec3(0.0, uTime * 0.3, 0.0)));   // foam on the surface
    }
    albedo = pow(base * tint, vec3(2.2));   // to linear space

    // phase 1: directional lighting
    vec3 result = CalcDirLight(dirLight, norm, viewDir);
    // phase 2: point lights
    for (int i = 0; i < NR_POINT_LIGHTS; i++)
        result += CalcPointLight(pointLights[i], norm, FragPos, viewDir);
    // phase 3: spot light
    result += CalcSpotLight(spotLight, norm, FragPos, viewDir);

    result += emissive + pow(liquidGlow, vec3(2.2)) * tint * glowTex + liquidAdd * tint;
    FragColor = vec4(pow(result, vec3(1.0 / 2.2)), 1.0);   // gamma correction
}

// calculates the color when using a directional light.
vec3 CalcDirLight(DirLight light, vec3 normal, vec3 viewDir)
{
    vec3 lightDir = normalize(-light.direction);
    // diffuse shading
    float diff = max(dot(normal, lightDir), 0.0);
    // specular shading
    vec3 reflectDir = reflect(-lightDir, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);
    // combine results
    vec3 ambient = light.ambient * albedo;
    vec3 diffuse = light.diffuse * diff * albedo;
    vec3 specular = light.specular * spec * vec3(texture(material.specular, TexCoords));
    return (ambient + diffuse + specular);
}

// calculates the color when using a point light.
vec3 CalcPointLight(PointLight light, vec3 normal, vec3 fragPos, vec3 viewDir)
{
    vec3 lightDir = normalize(light.position - fragPos);
    // diffuse shading
    float diff = max(dot(normal, lightDir), 0.0);
    // specular shading
    vec3 reflectDir = reflect(-lightDir, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);
    // attenuation
    float distance = length(light.position - fragPos);
    float attenuation = 1.0 / (light.constant + light.linear * distance + light.quadratic * (distance * distance));
    // combine results
    vec3 ambient = light.ambient * albedo;
    vec3 diffuse = light.diffuse * diff * albedo;
    vec3 specular = light.specular * spec * vec3(texture(material.specular, TexCoords));
    ambient *= attenuation;
    diffuse *= attenuation;
    specular *= attenuation;
    return (ambient + diffuse + specular);
}

// calculates the color when using a spot light.
vec3 CalcSpotLight(SpotLight light, vec3 normal, vec3 fragPos, vec3 viewDir)
{
    vec3 lightDir = normalize(light.position - fragPos);
    // diffuse shading
    float diff = max(dot(normal, lightDir), 0.0);
    // specular shading
    vec3 reflectDir = reflect(-lightDir, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), material.shininess);
    // attenuation
    float distance = length(light.position - fragPos);
    float attenuation = 1.0 / (light.constant + light.linear * distance + light.quadratic * (distance * distance));
    // spotlight intensity
    float theta = dot(lightDir, normalize(-light.direction));
    float epsilon = light.cutOff - light.outerCutOff;
    float intensity = clamp((theta - light.outerCutOff) / epsilon, 0.0, 1.0);
    // combine results
    vec3 ambient = light.ambient * albedo;
    vec3 diffuse = light.diffuse * diff * albedo;
    vec3 specular = light.specular * spec * vec3(texture(material.specular, TexCoords));
    ambient *= attenuation * intensity;
    diffuse *= attenuation * intensity;
    specular *= attenuation * intensity;
    return (ambient + diffuse + specular);
}
)";


// ---------------------------------------------------------------------
// small helpers
// ---------------------------------------------------------------------
Room& CurrentRoom() { return *rooms[gRoom]; }

glm::vec3 FlatFront()
{
    glm::vec3 f(camera.Front.x, 0.0f, camera.Front.z);
    return glm::normalize(f);
}

glm::vec3 HeadPos() { return playerPos + glm::vec3(0.0f, kEyeHeight, 0.0f); }

// the camera pose the player normally sees (first or third person)
void PlayerPose(glm::vec3& eye, glm::vec3& target)
{
    if (!gThirdPerson)
    {
        eye = HeadPos();
        target = eye + camera.Front;
    }
    else
    {
        orbit.FollowBehind(playerPos + glm::vec3(0.0f, kEyeHeight, 0.0f), camera.Yaw, camera.Pitch);
        eye = orbit.Position();
        target = orbit.target;

        // keep the camera inside the room (it would otherwise end up behind a wall)
        const Room& r = CurrentRoom();
        eye.x = glm::clamp(eye.x, r.minB.x + 0.3f, r.maxB.x - 0.3f);
        eye.z = glm::clamp(eye.z, r.minB.z + 0.3f, r.maxB.z - 0.3f);
        eye.y = glm::clamp(eye.y, 0.4f, r.wallHeight - 0.2f);
    }
}

// biggest side of an object in world units (used to place the interaction camera)
float ObjectExtent(const SceneObject& o)
{
    glm::vec3 size = o.model->boundsMax - o.model->boundsMin;
    float s = o.height / std::max(size.y, 0.0001f);
    return std::max(std::max(size.x, size.y), size.z) * s;
}

// camera pose while an interaction runs: glide to the object's own preset, then back
void InteractionPose(glm::vec3& eye, glm::vec3& target)
{
    const Interaction& in = gActive->interaction;
    glm::vec3 focus = gActive->Center();
    float dist = std::max(0.9f, ObjectExtent(*gActive) * 1.25f);
    glm::vec3 presetEye = focus + in.camDir * dist + glm::vec3(0.0f, gActive->height * 0.2f, 0.0f);
    float b = Smooth(gActive->t / 0.9f) * Smooth((in.duration - gActive->t) / 0.9f);
    eye    = glm::mix(gStartEye, presetEye, b);
    target = glm::mix(gStartTarget, focus, b);
}

// the interactive object the player may use right now (in range AND in view), or null
SceneObject* FindInteractable()
{
    SceneObject* best = nullptr;
    float bestDist = 1e9f;
    glm::vec3 front = FlatFront();
    for (auto& up : CurrentRoom().objects)
    {
        SceneObject& o = *up;
        if (!o.interactive) continue;
        glm::vec3 d(o.pos.x - playerPos.x, 0.0f, o.pos.z - playerPos.z);
        float dist = glm::length(d);
        if (dist > o.interaction.range || dist < 0.001f) continue;
        float cosA = glm::dot(front, d / dist);
        if (glm::degrees(std::acos(glm::clamp(cosA, -1.0f, 1.0f))) > o.interaction.maxAngleDeg) continue;
        if (dist < bestDist) { bestDist = dist; best = &o; }
    }
    return best;
}

void CancelInteraction()
{
    if (gActive) { gActive->active = false; gActive->t = 0.0f; gActive = nullptr; }
}

void TryInteract()
{
    if (gActive) return;
    SceneObject* o = FindInteractable();
    if (!o) return;                     // outside range / angle: nothing happens
    if (o->spotSwitch)                  // a wall switch: flips the room's spotlight at once and it stays that way
    {
        Room& room = CurrentRoom();
        room.spotOn = !room.spotOn;
        o->interaction.label = room.spotOn ? "TURN THE SPOTLIGHT OFF" : "TURN THE SPOTLIGHT ON";
        gAudio.Play(sClick, 0.9f);
        return;
    }
    gView = VIEW_PLAYER;
    PlayerPose(gStartEye, gStartTarget);
    gActive = o;
    o->active = true;
    o->t = 0.0f;
    gAudio.Play(sWhoosh, 0.7f);
}

void ResetPlayer()
{
    playerPos = CurrentRoom().playerStart;
    camera.Yaw = -90.0f;
    camera.Pitch = 0.0f;
    camera.ProcessMouseMovement(0.0f, 0.0f);   // refresh Front/Right/Up
}

void SwitchRoom(int index, bool viaDoor = false)
{
    if (index < 0 || index >= (int)rooms.size() || index == gRoom) return;
    CancelInteraction();
    gAudio.Play(sWhoosh, 0.6f);
    gRoom = index;
    ResetPlayer();
    if (viaDoor)   // you walked through the door: appear beside the other room's door, looking into the room
    {
        playerPos = CurrentRoom().arrivePos;
        camera.Yaw = CurrentRoom().arriveYaw;
        camera.ProcessMouseMovement(0.0f, 0.0f);
    }
}

// ---------------------------------------------------------------------
// lighting: 1 directional + 4 point + 1 spot, animated
// ---------------------------------------------------------------------
void SetLights(Shader& sh, const Room& room, float time)
{
    float h = gHorrorAmt;
    sh.setFloat("uTime", time);

    // directional light (moonlight): dims and turns red in horror mode
    glm::vec3 tint = glm::mix(room.dirColor, glm::vec3(0.6f, 0.08f, 0.08f), h);
    float dscale = gIntensity * glm::mix(1.0f, 0.4f, h);
    if (room.stormy && HashNoise((int)(time * 7.0f), 91) > 0.9f) dscale *= 2.6f;   // lightning flash
    for (const auto& up : room.objects)                                            // "bring it to life": lightning
        if (up->active && up->interaction.flash && HashNoise((int)(time * 18.0f), 5) > 0.45f) dscale *= 3.0f;
    glm::vec3 dir = room.dirDirection + glm::vec3(0.5f * h * std::sin(time * 0.6f), 0.0f, 0.3f * h * std::sin(time * 0.43f));
    sh.setVec3("dirLight.direction", dir);
    sh.setVec3("dirLight.ambient",  tint * 0.30f * dscale);
    sh.setVec3("dirLight.diffuse",  tint * 0.80f * dscale);
    sh.setVec3("dirLight.specular", tint * 0.40f * dscale);

    // point lights: always pulse a little; flicker and black out in horror mode
    for (int i = 0; i < 4; i++)
    {
        glm::vec3 color = room.pointLights[i].color;
        if (i == 0)   // the machine glow slowly changes color by itself
            color = glm::mix(color, 0.5f + 0.5f * glm::cos(time * 0.7f + glm::vec3(0.0f, 2.0f, 4.0f)), 0.5f);

        float calm = 0.85f + 0.15f * std::sin(time * (1.1f + 0.3f * i) + (float)i);
        float n = HashNoise((int)(time * 10.0f) + i * 13, i);
        float creepy = (n < 0.22f) ? 0.05f : 0.55f + 0.35f * HashNoise((int)(time * 30.0f), i);
        float f = glm::mix(calm, creepy, h) * gIntensity;
        for (const auto& up : room.objects)          // lamps and coils own a light: switch it, flare it
        {
            const SceneObject& o = *up;
            if (o.lightIndex != i) continue;
            if (o.interaction.type == INTERACT_TOGGLE)       // a lamp: dark until used, lit while the interaction plays
                f = o.active ? 2.4f * Envelope(o.t / o.interaction.duration) : 0.0f;
            if (o.active && o.interaction.type == INTERACT_PULSE) f *= 1.0f + 2.5f * Envelope(o.t / o.interaction.duration);
        }

        std::string p = "pointLights[" + std::to_string(i) + "].";
        sh.setVec3(p + "position", room.pointLights[i].pos);
        sh.setVec3(p + "ambient",  color * 0.04f * f);
        sh.setVec3(p + "diffuse",  color * 0.65f * f);
        sh.setVec3(p + "specular", color * 0.40f * f);
        sh.setFloat(p + "constant",  1.0f);
        sh.setFloat(p + "linear",    0.09f);
        sh.setFloat(p + "quadratic", 0.032f);
    }

    // spotlight: the room's ceiling spot (a wall switch turns it on or off; it flickers and sways in horror mode)
    glm::vec3 sdir = room.spotDir + glm::vec3(0.06f * h * std::sin(time * 2.1f), 0.0f, 0.04f * h * std::sin(time * 1.7f));
    float on = room.spotOn ? gIntensity * 3.2f * (1.0f - h * (0.35f + 0.35f * std::sin(time * 11.0f))) : 0.0f;
    sh.setVec3("spotLight.position",  room.spotPos);
    sh.setVec3("spotLight.direction", sdir);
    sh.setVec3("spotLight.ambient",   0.0f, 0.0f, 0.0f);
    sh.setVec3("spotLight.diffuse",   room.spotColor * on);
    sh.setVec3("spotLight.specular",  room.spotColor * on * 0.6f);
    sh.setFloat("spotLight.constant",  1.0f);
    sh.setFloat("spotLight.linear",    0.05f);
    sh.setFloat("spotLight.quadratic", 0.012f);
    sh.setFloat("spotLight.cutOff",      glm::cos(glm::radians(30.0f)));
    sh.setFloat("spotLight.outerCutOff", glm::cos(glm::radians(46.0f)));
}

// ---------------------------------------------------------------------
// drawing
// ---------------------------------------------------------------------
void DrawObject(Shader& sh, SceneObject& o, float time, float horror)
{
    int ti;
    float s;
    glm::mat4 M = ObjectMatrix(o, time, horror, ti, s);
    sh.setMat4("model", M);
    sh.setFloat("uObjScale", s);
    sh.setVec3("tint", ti >= 0 ? o.interaction.tints[ti] : glm::vec3(1.0f));
    sh.setVec3("emissive", 0.0f, 0.0f, 0.0f);
    o.model->Draw(sh);
}

void RenderRoom(Shader& sh, Room& room, float time, bool drawPlayer)
{
    sh.setMat4("model", glm::mat4(1.0f));
    sh.setFloat("uObjScale", 1.0f);
    sh.setVec3("tint", 1.0f, 1.0f, 1.0f);
    sh.setVec3("emissive", 0.0f, 0.0f, 0.0f);
    room.floor->Draw(sh, gGraySpecular);
    for (Wall& w : room.walls)
    {
        // in Front / Side view the wall nearest the camera would hide the room
        if (gView == VIEW_FRONT && w.side == 1) continue;
        if (gView == VIEW_SIDE  && w.side == 3) continue;
        w.mesh.Draw(sh, gGraySpecular);
    }
    if (gView == VIEW_PLAYER)              // a ceiling would hide the room in the Top view
    {
        room.ceiling->Draw(sh, gGraySpecular);
        for (Lamp& l : room.lamps)
        {
            sh.setVec3("emissive", l.color);   // glowing panel
            l.mesh.Draw(sh, gGraySpecular);
        }
        sh.setVec3("emissive", 0.0f, 0.0f, 0.0f);
    }
    for (Mesh& d : room.decor) d.Draw(sh, gGraySpecular);
    if (room.spotLens)   // the spot's lens glows only while the switch has it on
    {
        sh.setVec3("emissive", room.spotOn ? room.spotColor * 0.95f : glm::vec3(0.0f));
        room.spotLens->Draw(sh, gGraySpecular);
        sh.setVec3("emissive", 0.0f, 0.0f, 0.0f);
    }
    for (auto& o : room.objects) DrawObject(sh, *o, time, gHorrorAmt);

    if (drawPlayer)
    {
        gPlayer.pos = playerPos;
        gPlayer.yawDeg = 90.0f - camera.Yaw + kPlayerYawOffset;
        DrawObject(sh, gPlayer, time, 0.0f);
    }
}

// ---------------------------------------------------------------------
// HUD: the four view buttons, prompts and key help
// ---------------------------------------------------------------------
struct Button { float x, y, w, h; std::string label; ViewMode mode; bool perspective; };

std::vector<Button> HudButtons(Hud& hud)
{
    const char* labels[4] = { "1  TOP", "2  FRONT", "3  SIDE", "4  PERSPECTIVE" };
    std::vector<Button> out;
    float x = 12.0f;
    for (int i = 0; i < 4; i++)
    {
        float w = hud.TextWidth(labels[i], 1.8f) + 26.0f;
        out.push_back({ x, 12.0f, w, 32.0f, labels[i], (ViewMode)(i + 1), i == 3 });   // 1 Top, 2 Front, 3 Side, 4 Perspective
        x += w + 8.0f;
    }
    return out;
}

// floating name above every object, so the player knows what it is
// "*" marks the four interactive objects; the one that can be used right now turns gold
void DrawLabels(Hud& hud, const glm::mat4& viewProj, SceneObject* candidate)
{
    for (auto& up : CurrentRoom().objects)
    {
        SceneObject& o = *up;
        if (!o.showLabel || !o.interactive) continue;     // only the interactive objects are named
        float dist = glm::length(glm::vec3(o.pos.x - playerPos.x, 0.0f, o.pos.z - playerPos.z));
        if (gView == VIEW_PLAYER && dist > 8.0f) continue;       // keep the screen readable

        glm::vec4 c = viewProj * glm::vec4(o.pos + glm::vec3(0.0f, o.height + 0.25f, 0.0f), 1.0f);
        if (c.w <= 0.0f) continue;                                // behind the camera
        float sx = (c.x / c.w * 0.5f + 0.5f) * gWidth;
        float sy = (1.0f - (c.y / c.w * 0.5f + 0.5f)) * gHeight;
        if (sx < 0.0f || sx > gWidth || sy < 60.0f || sy > gHeight - 50.0f) continue;

        bool ready = (&o == candidate);
        std::string text = (o.interactive ? "* " : "") + o.name;
        float scale = (gView == VIEW_PLAYER) ? 1.5f : 1.2f;
        float w = hud.TextWidth(text, scale);
        glm::vec4 bg = ready ? glm::vec4(0.95f, 0.75f, 0.10f, 0.92f)
                     : o.interactive ? glm::vec4(0.05f, 0.30f, 0.40f, 0.85f)
                                     : glm::vec4(0.0f, 0.0f, 0.0f, 0.55f);
        hud.Rect(sx - w * 0.5f - 6.0f, sy - 11.0f, w + 12.0f, 20.0f, bg);
        hud.Text(sx - w * 0.5f, sy - 7.0f, text, ready ? glm::vec4(0, 0, 0, 1) : glm::vec4(1.0f), scale);
    }
}

void DrawHud(Hud& hud, SceneObject* candidate, float time, const glm::mat4& viewProj)
{
    hud.Begin((float)gWidth, (float)gHeight);
    if (gLabels) DrawLabels(hud, viewProj, gActive ? nullptr : candidate);

    for (const Button& b : HudButtons(hud))
    {
        bool on = b.perspective ? (gView == VIEW_PLAYER) : (gView == b.mode);
        hud.Rect(b.x, b.y, b.w, b.h, on ? glm::vec4(0.15f, 0.55f, 0.35f, 0.85f) : glm::vec4(0.05f, 0.07f, 0.1f, 0.7f));
        hud.Text(b.x + 13.0f, b.y + 9.0f, b.label, glm::vec4(1.0f), 1.8f);
    }

    std::string cam = (gView != VIEW_PLAYER) ? "FIXED VIEW" : (gThirdPerson ? "THIRD PERSON" : "FIRST PERSON");
    hud.Text(12.0f, 54.0f, CurrentRoom().name + "   -   " + cam, glm::vec4(0.8f, 0.95f, 1.0f, 1.0f), 1.8f);
    {   // the sound button (key M, or click it)
        const char* label = gAudio.muted ? "M  SOUND OFF" : "M  SOUND ON";
        hud.Rect((float)gWidth - 390.0f, 40.0f, 190.0f, 28.0f, gAudio.muted ? glm::vec4(0.55f, 0.1f, 0.1f, 0.8f) : glm::vec4(0.1f, 0.4f, 0.25f, 0.8f));
        hud.Text((float)gWidth - 380.0f, 46.0f, label, glm::vec4(1.0f), 1.6f);
    }
    hud.Text((float)gWidth - 390.0f, 14.0f, "5 MAIN LAB    6 FRANKENSTEIN LAB", glm::vec4(0.8f, 0.95f, 1.0f, 1.0f), 1.6f);

    if (gHorrorAmt > 0.01f && std::fmod(time, 1.2f) < 0.8f)
        hud.Text((float)gWidth - 140.0f, 40.0f, "HORROR", glm::vec4(1.0f, 0.15f, 0.1f, 1.0f), 2.4f);

    if (candidate && !gActive)
    {
        std::string s = "[E]  " + candidate->interaction.label;
        float w = hud.TextWidth(s, 2.2f);
        hud.Rect(gWidth * 0.5f - w * 0.5f - 14.0f, gHeight - 118.0f, w + 28.0f, 36.0f, glm::vec4(0.0f, 0.0f, 0.0f, 0.6f));
        hud.Text(gWidth * 0.5f - w * 0.5f, gHeight - 109.0f, s, glm::vec4(1.0f, 0.9f, 0.3f, 1.0f), 2.2f);
    }

    hud.Rect(0.0f, (float)gHeight - 48.0f, (float)gWidth, 48.0f, glm::vec4(0.0f, 0.0f, 0.0f, 0.55f));
    hud.Text(12.0f, (float)gHeight - 34.0f,
             "WASD MOVE   ARROWS TURN   E INTERACT   H HORROR   M MUTE   Z/X LIGHT LEVEL   (* = INTERACTIVE)",
             glm::vec4(1.0f, 1.0f, 1.0f, 0.8f), 1.5f);
    hud.End();
}

// ---------------------------------------------------------------------
// input
// ---------------------------------------------------------------------
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    if (action != GLFW_PRESS) return;
    switch (key)
    {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, true); break;
    case GLFW_KEY_1: if (!gActive) gView = VIEW_TOP;   break;
    case GLFW_KEY_2: if (!gActive) gView = VIEW_FRONT; break;
    case GLFW_KEY_3: if (!gActive) gView = VIEW_SIDE;  break;
    case GLFW_KEY_4:
        if (gActive) break;
        if (gView == VIEW_PLAYER) gThirdPerson = !gThirdPerson;   // toggles the two perspective views
        else                      gView = VIEW_PLAYER;
        break;
    case GLFW_KEY_5: SwitchRoom(0); break;
    case GLFW_KEY_6: SwitchRoom(1); break;
    case GLFW_KEY_E: TryInteract(); break;
    case GLFW_KEY_H:
        gHorror = !gHorror;
        gAudio.Play(gHorror ? sHorrorOn : sHorrorOff, gHorror ? 1.0f : 0.8f);
        gBeatTimer = 1.2f; gCreakTimer = 3.5f;
        break;
    case GLFW_KEY_M: gAudio.SetMuted(!gAudio.muted); break;
    }
}

Hud* gHud = nullptr;

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
{
    if (button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS || !gHud || gActive) return;
    double mx, my; int ww, wh;
    glfwGetCursorPos(window, &mx, &my);
    glfwGetWindowSize(window, &ww, &wh);
    mx *= (double)gWidth / ww; my *= (double)gHeight / wh;
    if (mx >= gWidth - 390.0f && mx <= gWidth - 200.0f && my >= 40.0f && my <= 68.0f) { gAudio.SetMuted(!gAudio.muted); return; }
    for (const Button& b : HudButtons(*gHud))
        if (mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h)
        {
            if (b.perspective) { if (gView == VIEW_PLAYER) gThirdPerson = !gThirdPerson; else gView = VIEW_PLAYER; }
            else gView = b.mode;
        }
}

void processInput(GLFWwindow* window)
{
    if (gActive) return;   // the camera is busy with an interaction

    // turn / look with the arrow keys
    float turn = kTurnSpeed * deltaTime / camera.MouseSensitivity;
    float dx = 0.0f, dy = 0.0f;
    if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) dx += turn;
    if (glfwGetKey(window, GLFW_KEY_LEFT)  == GLFW_PRESS) dx -= turn;
    if (glfwGetKey(window, GLFW_KEY_UP)    == GLFW_PRESS) dy += turn;
    if (glfwGetKey(window, GLFW_KEY_DOWN)  == GLFW_PRESS) dy -= turn;
    if (dx != 0.0f || dy != 0.0f) camera.ProcessMouseMovement(dx, dy);

    // walk on the floor plane (time based)
    glm::vec3 front = FlatFront();
    glm::vec3 right = glm::normalize(glm::cross(front, glm::vec3(0.0f, 1.0f, 0.0f)));
    glm::vec3 move(0.0f), before = playerPos;
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) move += front;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) move -= front;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) move += right;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) move -= right;
    if (glm::length(move) > 0.0f) playerPos += glm::normalize(move) * kMoveSpeed * deltaTime;

    // do not walk through the furniture: push the player out of each object's footprint
    const Room& r = CurrentRoom();
    for (const auto& up : r.objects)
    {
        const SceneObject& o = *up;
        if (o.pos.y > 0.1f) continue;                                          // stands on something else
        if (o.interactive && o.leadsTo >= 0) continue;                         // doors
        glm::vec2 h = FootprintHalf(o) + glm::vec2(0.3f);                      // + the player's radius
        float dx = playerPos.x - o.pos.x, dz = playerPos.z - o.pos.z;
        if (std::fabs(dx) < h.x && std::fabs(dz) < h.y)
        {
            float px = h.x - std::fabs(dx), pz = h.y - std::fabs(dz);
            if (px < pz) playerPos.x += (dx >= 0.0f ? px : -px);
            else         playerPos.z += (dz >= 0.0f ? pz : -pz);
        }
    }

    // room boundaries (left, right, forward, backward)
    glm::vec3 beforeClamp = playerPos;
    playerPos.x = glm::clamp(playerPos.x, r.minB.x + 0.5f, r.maxB.x - 0.5f);
    playerPos.z = glm::clamp(playerPos.z, r.minB.z + 0.6f, r.maxB.z - 0.5f);
    gBumpCooldown -= deltaTime;
    if (glm::length(playerPos - beforeClamp) > 0.0005f && gBumpCooldown <= 0.0f)   // walked into a boundary
    {
        gAudio.Play(sThud, 0.8f);
        gBumpCooldown = 0.6f;
    }

    // footsteps: one every 1.5 m actually walked (about half a second apart) (nothing while standing still or pushing against a wall)
    gStepDist += glm::length(playerPos - before);
    if (gStepDist >= 1.5f)
    {
        gStepDist = 0.0f;
        gStepFoot = !gStepFoot;
        gAudio.Play(gStepFoot ? sStepA : sStepB, 0.6f);
    }

    // light intensity
    if (glfwGetKey(window, GLFW_KEY_X) == GLFW_PRESS) gIntensity = std::min(2.0f, gIntensity + deltaTime);
    if (glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS) gIntensity = std::max(0.2f, gIntensity - deltaTime);
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    if (width == 0 || height == 0) return;
    gWidth = width; gHeight = height;
    glViewport(0, 0, width, height);
}

// ---------------------------------------------------------------------
// debug helper: --shot file.ppm [--scene n] [--view n] [--third] [--horror]
//               [--pos x z yaw] [--interact] [--frames n]
// saves one frame and quits (used to check the scenes without playing)
// ---------------------------------------------------------------------
void SaveScreenshot(const char* path)
{
    std::vector<unsigned char> px(gWidth * gHeight * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, gWidth, gHeight, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    FILE* f = std::fopen(path, "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", gWidth, gHeight);
    for (int y = gHeight - 1; y >= 0; y--) std::fwrite(&px[y * gWidth * 3], 1, gWidth * 3, f);
    std::fclose(f);
}

int main()
{
    // find the project folder (models/ and textures/) even when the exe is started from x64\Release or by double-click
    {
        namespace fs = std::filesystem;
        fs::path p = fs::current_path();
        for (int up = 0; up < 5 && !fs::exists(p / "textures"); up++)
            p = p.parent_path();
        if (fs::exists(p / "textures")) fs::current_path(p);
    }
    const char* shotPath = nullptr;
    int  startRoom = 0, startView = 0, shotFrames = 3;
    bool startThird = false, startHorror = false, startInteract = false, hasPos = false;
    float posX = 0, posZ = 0, posYaw = -90;
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(gWidth, gHeight, "Mad Scientist Lab", NULL, NULL);
    if (window == NULL)
    {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetKeyCallback(window, key_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }
    glfwGetFramebufferSize(window, &gWidth, &gHeight);
    glViewport(0, 0, gWidth, gHeight);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);

    Shader lightingShader(lightingVS, lightingFS);
    Hud hud;
    gHud = &hud;
    gGraySpecular = MakeSolidTexture(80, 80, 80);

    // generated textures, then the rooms and the player
    LabTextures tex;
    tex.Load("textures/");          // real photo textures
    gPaint.Make();                  // flat colors for parts made in code

    rooms.emplace_back(new Room());  BuildRoom1(*rooms.back(), tex);
    rooms.emplace_back(new Room());  BuildRoom2(*rooms.back(), tex);

    gPlayer.name = "player";
    gPlayer.model = MakeScientist("models/human/CesiumMan.gltf", tex);
    gPlayer.height = 1.8f;

    gRoom = 0;
    ResetPlayer();
    if (startRoom > 0) SwitchRoom(startRoom);
    if (startView >= 1 && startView <= 3) gView = (ViewMode)startView;
    gThirdPerson = startThird || startView == 4;
    gHorror = startHorror;
    if (!shotPath)   // the sound effects are made in code; none is played when only taking screenshots
    {
        sStepA = Sfx::Step(1.0f);  sStepB = Sfx::Step(0.9f);
        sHorrorOn = Sfx::HorrorOn();  sHorrorOff = Sfx::HorrorOff();
        sHeartbeat = Sfx::Heartbeat();
        sWhoosh = Sfx::Whoosh();  sClick = Sfx::Click();  sThud = Sfx::Thud();
        sCreakLow = Sfx::Creak(260.0f);  sCreakHigh = Sfx::Creak(620.0f);
        gAudio.Init();
    }
    if (hasPos) { playerPos = glm::vec3(posX, 0.0f, posZ); camera.Yaw = posYaw; camera.ProcessMouseMovement(0, 0); }
    if (startInteract) TryInteract();

    lightingShader.use();
    lightingShader.setInt("material.diffuse", 0);
    lightingShader.setInt("material.specular", 1);
    lightingShader.setInt("detailTex", 2);

    int frame = 0;
    while (!glfwWindowShouldClose(window))
    {
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = std::min(currentFrame - lastFrame, 0.1f);   // cap so a stall cannot teleport the player
        lastFrame = currentFrame;
        if (shotPath) deltaTime = 1.0f / 30.0f;                 // fixed steps for screenshots
        float time = shotPath ? frame / 30.0f : currentFrame;

        processInput(window);

        // horror sounds: a heartbeat and now and then a creak or whisper
        if (!shotPath && gHorror && !gActive)
        {
            gBeatTimer -= deltaTime; gCreakTimer -= deltaTime;
            if (gBeatTimer <= 0.0f)  { gAudio.Play(sHeartbeat, 0.9f); gBeatTimer = 0.95f; }
            if (gCreakTimer <= 0.0f) { gAudio.Play(std::rand() % 2 ? sCreakLow : sCreakHigh, 0.6f); gCreakTimer = 4.0f + 5.0f * Sfx::Rand01(); }
        }

        // horror effect eases in and out
        float target = gHorror ? 1.0f : 0.0f;
        gHorrorAmt += glm::clamp(target - gHorrorAmt, -1.0f, 1.0f) * std::min(1.0f, deltaTime * 1.5f);
        if (shotPath) gHorrorAmt = target;

        // interaction timer
        if (gActive)
        {
            gActive->t += deltaTime;
            if (gActive->t >= gActive->interaction.duration)
            {
                int next = gActive->leadsTo;
                CancelInteraction();   // camera returns to normal, the object is back in its initial state
                if (next >= 0) SwitchRoom(next, true);   // a door: continue into the room behind it
            }
        }

        Room& room = CurrentRoom();
        float aspect = (float)gWidth / (float)gHeight;

        // ----- which camera? -----
        glm::vec3 eye, targetPt;
        glm::mat4 view, projection;
        if (gActive)
        {
            InteractionPose(eye, targetPt);
            view = glm::lookAt(eye, targetPt, glm::vec3(0, 1, 0));
            projection = glm::perspective(glm::radians(45.0f), aspect, 0.1f, 100.0f);
        }
        else if (gView == VIEW_PLAYER)
        {
            PlayerPose(eye, targetPt);
            view = glm::lookAt(eye, targetPt, glm::vec3(0, 1, 0));
            projection = glm::perspective(glm::radians(camera.Zoom), aspect, 0.1f, 100.0f);
        }
        else
        {
            FixedView fv = MakeFixedView(gView, room.minB, room.maxB, room.wallHeight, aspect);
            view = fv.view; projection = fv.projection; eye = fv.eye;
        }

        // horror: the camera shakes
        if (gHorrorAmt > 0.0f)
        {
            float k = gHorrorAmt;
            glm::mat4 shake(1.0f);
            shake = glm::rotate(shake, k * 0.010f * std::sin(time * 37.0f),        glm::vec3(1, 0, 0));
            shake = glm::rotate(shake, k * 0.012f * std::sin(time * 29.0f + 1.0f), glm::vec3(0, 1, 0));
            shake = glm::rotate(shake, k * 0.008f * std::sin(time * 23.0f + 2.0f), glm::vec3(0, 0, 1));
            view = shake * view;
        }

        // ----- render -----
        glm::vec3 clear = glm::mix(glm::vec3(0.04f, 0.05f, 0.08f), glm::vec3(0.10f, 0.0f, 0.0f), gHorrorAmt);
        glClearColor(clear.r, clear.g, clear.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        lightingShader.use();
        lightingShader.setVec3("viewPos", eye);
        lightingShader.setFloat("material.shininess", 32.0f);
        SetLights(lightingShader, room, time);
        lightingShader.setMat4("projection", projection);
        lightingShader.setMat4("view", view);

        bool firstPerson = (gView == VIEW_PLAYER && !gThirdPerson && !gActive);
        // the scientist is hidden while an interaction plays, so he never blocks the interaction camera
        RenderRoom(lightingShader, room, time, !firstPerson && !gActive);

        DrawHud(hud, FindInteractable(), time, projection * view);

        frame++;

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    gAudio.Shutdown();
    glfwTerminate();
    return 0;
}
