#include <Lights.h>

#include <limits>

LightSample DirectionalLight::sample(const vec3& point) const
{
    LightSample s;
    s.lit = true;
    s.toLight = -direction;  // the light comes FROM the opposite of the direction it travels
    s.distance = std::numeric_limits<float>::infinity();
    return s;
}

LightSample SpotLight::sample(const vec3& point) const
{
    LightSample s;
    vec3 diff = position - point;
    s.distance = glm::length(diff);
    s.toLight = diff / s.distance;

    // The point is lit only if the angle between the spotlight direction and the
    // light-to-point direction (-L) is smaller than the cutoff angle:
    //   angle < cutoff  <=>  cos(angle) > cos(cutoff)
    s.lit = glm::dot(-s.toLight, direction) >= cosCutoff;
    return s;
}
