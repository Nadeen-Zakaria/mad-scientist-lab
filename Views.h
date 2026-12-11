// =====================================================================
//  Views.h : camera views for the Mad Scientist Lab
//  OrbitCamera follows the idea of the TA's CameraTransformVisualization:
//    dir = (cos p * sin y, sin p, cos p * cos y)
//    view = lookAt(target + dir * distance, target, up)
//  We use it for the third-person camera. Top / Front / Side are fixed
//  orthographic views that frame the whole room.
// =====================================================================
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

enum ViewMode { VIEW_PLAYER, VIEW_TOP, VIEW_FRONT, VIEW_SIDE };

// ---------------------------------------------------------------------
// orbit camera (third person)
// ---------------------------------------------------------------------
struct OrbitCamera
{
    glm::vec3 target = glm::vec3(0.0f);
    float yawDeg   = 0.0f;
    float pitchDeg = 20.0f;
    float distance = 3.5f;

    glm::vec3 Position() const
    {
        float y = glm::radians(yawDeg), p = glm::radians(pitchDeg);
        glm::vec3 dir(std::cos(p) * std::sin(y), std::sin(p), std::cos(p) * std::cos(y));
        return target + dir * distance;
    }

    glm::mat4 View() const
    {
        return glm::lookAt(Position(), target, glm::vec3(0.0f, 1.0f, 0.0f));
    }

    // put the camera behind a player that looks along (cos yaw, 0, sin yaw)
    // playerYawDeg uses the convention of camera.h (-90 = looking toward -z)
    void FollowBehind(const glm::vec3& playerHead, float playerYawDeg, float lookPitchDeg)
    {
        float yr = glm::radians(playerYawDeg);
        target   = playerHead;
        yawDeg   = glm::degrees(std::atan2(-std::cos(yr), -std::sin(yr)));
        pitchDeg = glm::clamp(15.0f - lookPitchDeg * 0.6f, -10.0f, 60.0f);
    }
};

// ---------------------------------------------------------------------
// fixed orthographic views that frame the whole room
// ---------------------------------------------------------------------
struct FixedView
{
    glm::mat4 view;
    glm::mat4 projection;
    glm::vec3 eye;
};

// minB / maxB: the room's floor corners (y = 0), height: wall height
inline FixedView MakeFixedView(ViewMode mode, const glm::vec3& minB, const glm::vec3& maxB,
                               float height, float aspect)
{
    glm::vec3 c  = (minB + maxB) * 0.5f;
    float hx = (maxB.x - minB.x) * 0.5f + 0.8f;
    float hz = (maxB.z - minB.z) * 0.5f + 0.8f;
    float hy = height * 0.5f + 0.4f;

    FixedView v;
    float halfW, halfH;

    if (mode == VIEW_TOP)
    {
        v.eye  = glm::vec3(c.x, 40.0f, c.z);
        v.view = glm::lookAt(v.eye, glm::vec3(c.x, 0.0f, c.z), glm::vec3(0.0f, 0.0f, -1.0f));
        halfW = std::max(hx, hz * aspect);
    }
    else if (mode == VIEW_FRONT)           // looking from +z toward -z
    {
        v.eye  = glm::vec3(c.x, hy, c.z + 40.0f);
        v.view = glm::lookAt(v.eye, glm::vec3(c.x, hy, c.z), glm::vec3(0.0f, 1.0f, 0.0f));
        halfW = std::max(hx, hy * aspect);
    }
    else                                   // VIEW_SIDE: looking from +x toward -x
    {
        v.eye  = glm::vec3(c.x + 40.0f, hy, c.z);
        v.view = glm::lookAt(v.eye, glm::vec3(c.x, hy, c.z), glm::vec3(0.0f, 1.0f, 0.0f));
        halfW = std::max(hz, hy * aspect);
    }
    halfH = halfW / aspect;
    v.projection = glm::ortho(-halfW, halfW, -halfH, halfH, 0.1f, 120.0f);
    return v;
}
