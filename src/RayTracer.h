#pragma once

#include <Scene.h>

#include <vector>

class RayTracer
{
public:
    /* phase1 = true: fixed screen (2x2 square at z = 0). false: free camera from the scene file (Phase 2) */
    RayTracer(const Scene& scene, bool phase1 = false);

    /* Renders the scene into an RGB image (3 bytes per pixel, top row first) */
    std::vector<unsigned char> render(int width, int height) const;

private:
    const Scene& m_Scene;

    /* The screen in 3D: its center, its axes (normalized) and its size */
    vec3 m_ScreenCenter;
    vec3 m_Right;
    vec3 m_Up;
    float m_ScreenWidth;
    float m_ScreenHeight;

    /* The ray from the camera through the center of pixel (i, j) - column i, row j from the top */
    Ray primaryRay(int i, int j, int width, int height) const;

    /* The closest object hit by the ray at a distance greater than tMin */
    HitInfo findClosestHit(const Ray& ray, float tMin) const;

    /* True if any object blocks the shadow ray before maxDistance (stops at the first blocker found) */
    bool isShadowed(const Ray& shadowRay, float maxDistance) const;

    /* Phong lighting at a hit point (local illumination: ambient + diffuse + specular) */
    vec3 phong(const Ray& ray, const HitInfo& hit) const;

    /* The color seen along a ray */
    vec3 trace(const Ray& ray, int depth) const;
};
