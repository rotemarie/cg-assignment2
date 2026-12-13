#pragma once

#include <Ray.h>

enum class MaterialType
{
    Normal,       // "o"
    Reflective,   // "r"
    Transparent   // "t"
};

struct Material
{
    MaterialType type = MaterialType::Normal;
    vec3 color = vec3(0.0f);   // used as both K_A and K_D
    float shininess = 1.0f;    // Phong exponent n
};

/* Base class for all geometric primitives in the scene */
class Object
{
public:
    Material material;

    virtual ~Object() = default;

    /* Returns the smallest t > tMin where the ray hits the object, or -1 if there is no hit */
    virtual float intersect(const Ray& ray, float tMin) const = 0;

    /* Outward surface normal at a point on the object (normalized) */
    virtual vec3 normalAt(const vec3& point) const = 0;

    /* Material color at a point (planes override this for the checkerboard pattern) */
    virtual vec3 colorAt(const vec3& point) const { return material.color; }
};

class Sphere : public Object
{
public:
    vec3 center;
    float radius;

    Sphere(const vec3& c, float r) : center(c), radius(r) {}

    float intersect(const Ray& ray, float tMin) const override;
    vec3 normalAt(const vec3& point) const override;

    /* The FARTHER intersection t1 (or -1). Used for the exit point of a ray travelling inside the sphere:
       the near root may be a tiny positive t caused by rounding at the entry point (PDF tip, p.8). */
    float intersectFar(const Ray& ray) const;
};

class Plane : public Object
{
public:
    vec3 normal;  // normalized (a, b, c)
    float d;      // d of the plane equation, scaled to match the normalized normal

    /* Size of one checkerboard square ("scaleParameter" in the assignment's code). Shared by all planes.
       0.5 for Part 1; the FFT bonus changes it. */
    static float checkerSize;

    Plane(const vec3& abc, float dValue);

    float intersect(const Ray& ray, float tMin) const override;
    vec3 normalAt(const vec3& point) const override { return normal; }
    vec3 colorAt(const vec3& point) const override;
};
