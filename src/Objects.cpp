#include <Objects.h>

#include <cmath>

/* ---------------- Sphere ---------------- */

float Sphere::intersect(const Ray& ray, float tMin) const
{
    // Ray: P(t) = O + tD, with |D| = 1.  Sphere: |P - C|^2 = r^2.
    // Substituting gives  t^2 + 2bt + c = 0  with  b = D.(O-C),  c = |O-C|^2 - r^2
    // (the t^2 coefficient is D.D = 1 because D is normalized).
    vec3 oc = ray.origin - center;
    float b = glm::dot(ray.direction, oc);

    // The discriminant is b^2 - c. Computed directly, b^2 and c can both be huge (~10^4 when the
    // camera is far away, as in scene21) and subtracting them loses most of the precision.
    // Equivalent form without that cancellation:  b^2 - c = r^2 - |OC - bD|^2,
    // where OC - bD is the vector from the center to the point on the ray closest to it.
    vec3 perp = oc - b * ray.direction;
    float discriminant = radius * radius - glm::dot(perp, perp);
    if (discriminant < 0.0f)
    {
        return -1.0f;  // the ray's line misses the sphere
    }

    // Two solutions t0 <= t1 (equal when the ray just touches the sphere)
    float sq = std::sqrt(discriminant);
    float t0 = -b - sq;
    float t1 = -b + sq;

    // Return the nearest one in front of the ray's start.
    // t0 < tMin < t1 happens when the ray starts inside the sphere.
    if (t0 > tMin)
    {
        return t0;
    }
    if (t1 > tMin)
    {
        return t1;
    }
    return -1.0f;  // the sphere is behind the ray
}

float Sphere::intersectFar(const Ray& ray) const
{
    // Same math as intersect(), but always returns the larger root t1 = -b + sqrt(discriminant)
    vec3 oc = ray.origin - center;
    float b = glm::dot(ray.direction, oc);
    vec3 perp = oc - b * ray.direction;
    float discriminant = radius * radius - glm::dot(perp, perp);
    if (discriminant < 0.0f)
    {
        return -1.0f;
    }
    float t1 = -b + std::sqrt(discriminant);
    return (t1 > 0.0f) ? t1 : -1.0f;
}

vec3 Sphere::normalAt(const vec3& point) const
{
    return glm::normalize(point - center);
}

/* ---------------- Plane ---------------- */

float Plane::checkerSize = 0.5f;

Plane::Plane(const vec3& abc, float dValue)
{
    // Normalize (a, b, c) and divide d by the same length, so the plane equation stays the same:
    // (a/L)x + (b/L)y + (c/L)z + d/L = 0  <=>  ax + by + cz + d = 0
    float length = glm::length(abc);
    normal = abc / length;
    d = dValue / length;
}

float Plane::intersect(const Ray& ray, float tMin) const
{
    // Plane: N.P + d = 0.  Ray: P(t) = O + tD.
    // N.(O + tD) + d = 0  =>  t = -(N.O + d) / (N.D)
    float denom = glm::dot(normal, ray.direction);
    if (std::fabs(denom) < 1e-8f)
    {
        return -1.0f;  // ray is parallel to the plane (N.D = 0): no single hit point
    }
    float t = -(glm::dot(normal, ray.origin) + d) / denom;
    return (t > tMin) ? t : -1.0f;  // t <= tMin: the plane is behind the ray
}

/* Checkerboard pattern (as given in the assignment, with an adjustable square size).
   The given code had the constant 0.5 in "(0.5 - x)"; it is replaced by scaleParameter so that the
   squares next to x = 0 (and y = 0) keep the right width for any size. For 0.5 nothing changes. */
vec3 Plane::colorAt(const vec3& hitPoint) const
{
    const vec3& rgbColor = material.color;
    float scaleParameter = checkerSize;
    float checkerboard = 0;
    if (hitPoint.x < 0)
    {
        checkerboard += std::floor((scaleParameter - hitPoint.x) / scaleParameter);
    }
    else
    {
        checkerboard += std::floor(hitPoint.x / scaleParameter);
    }
    if (hitPoint.y < 0)
    {
        checkerboard += std::floor((scaleParameter - hitPoint.y) / scaleParameter);
    }
    else
    {
        checkerboard += std::floor(hitPoint.y / scaleParameter);
    }
    checkerboard = (checkerboard * 0.5f) - int(checkerboard * 0.5f);
    checkerboard *= 2;
    if (checkerboard > 0.5f)
    {
        return 0.5f * rgbColor;
    }
    return rgbColor;
}
