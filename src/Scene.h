#pragma once

#include <Objects.h>
#include <Lights.h>

#include <memory>
#include <string>
#include <vector>

/* Everything read from a scene definition file */
struct Scene
{
    // Camera ("e", "u", "f")
    vec3 eye = vec3(0.0f);
    float screenDistance = 1.0f;
    vec3 up = vec3(0.0f, 1.0f, 0.0f);
    float screenHeight = 2.0f;
    vec3 forward = vec3(0.0f, 0.0f, -1.0f);
    float screenWidth = 2.0f;

    // Global ambient intensity I_A ("a")
    vec3 ambient = vec3(0.0f);

    std::vector<std::unique_ptr<Object>> objects;
    std::vector<std::unique_ptr<Light>> lights;
};

/* Reads a scene definition file into "scene". Returns false if the file can't be read or is malformed. */
bool loadScene(const std::string& filepath, Scene& scene);

/* Prints the scene contents (for debugging) */
void printScene(const Scene& scene);
