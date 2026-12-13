#include <Scene.h>

#include <fstream>
#include <iostream>
#include <sstream>

using glm::vec4;

/* One "o" / "r" / "t" line */
struct ObjectLine
{
    MaterialType type;
    vec4 values;
};

bool loadScene(const std::string& filepath, Scene& scene)
{
    std::ifstream file(filepath);
    if (!file)
    {
        std::cerr << "Error: can't open scene file '" << filepath << "'" << std::endl;
        return false;
    }

    // pass 1: read every line and group the values by their tag.
    // Collecting first -> building afterwards
    // this means the order of the lines in the file doesn't matter, only the order of lines with the same tag.
    std::vector<ObjectLine> objectLines;
    std::vector<vec4> colorLines, directionLines, positionLines, intensityLines;

    std::string line;
    int lineNumber = 0;
    while (std::getline(file, line))
    {
        lineNumber++;
        std::istringstream stream(line);
        std::string tag;
        if (!(stream >> tag))
        {
            continue; 
        }

        vec4 v;
        if (!(stream >> v.x >> v.y >> v.z >> v.w))
        {
            std::cerr << "Error: line " << lineNumber << " needs 4 numbers: '" << line << "'" << std::endl;
            return false;
        }

        if      (tag == "e") { scene.eye = vec3(v);     scene.screenDistance = v.w; }
        else if (tag == "u") { scene.up = vec3(v);      scene.screenHeight = v.w; }
        else if (tag == "f") { scene.forward = vec3(v); scene.screenWidth = v.w; }
        else if (tag == "a") { scene.ambient = vec3(v); }
        else if (tag == "o") { objectLines.push_back({ MaterialType::Normal, v }); }
        else if (tag == "r") { objectLines.push_back({ MaterialType::Reflective, v }); }
        else if (tag == "t") { objectLines.push_back({ MaterialType::Transparent, v }); }
        else if (tag == "c") { colorLines.push_back(v); }
        else if (tag == "d") { directionLines.push_back(v); }
        else if (tag == "p") { positionLines.push_back(v); }
        else if (tag == "i") { intensityLines.push_back(v); }
        else
        {
            std::cerr << "Warning: unknown tag '" << tag << "' on line " << lineNumber << std::endl;
        }
    }

    // Pass 2a: objects. The i-th "c" line belongs to the i-th object line.
    if (colorLines.size() != objectLines.size())
    {
        std::cerr << "Error: " << objectLines.size() << " objects but " << colorLines.size() << " colors" << std::endl;
        return false;
    }
    for (size_t i = 0; i < objectLines.size(); i++)
    {
        const vec4& v = objectLines[i].values;
        std::unique_ptr<Object> object;
        if (v.w > 0.0f)
        {
            object = std::make_unique<Sphere>(vec3(v), v.w);  // (x, y, z, r)
        }
        else
        {
            object = std::make_unique<Plane>(vec3(v), v.w);   // (a, b, c, d)
        }
        object->material.type = objectLines[i].type;
        object->material.color = vec3(colorLines[i]);
        object->material.shininess = colorLines[i].w;
        scene.objects.push_back(std::move(object));
    }

    // Pass 2b: lights. The i-th "i" line belongs to the i-th "d" line,
    // and the j-th "p" line belongs to the j-th spotlight.
    if (intensityLines.size() != directionLines.size())
    {
        std::cerr << "Error: " << directionLines.size() << " lights but " << intensityLines.size() << " intensities" << std::endl;
        return false;
    }
    size_t spotIndex = 0;
    for (size_t i = 0; i < directionLines.size(); i++)
    {
        const vec4& v = directionLines[i];
        std::unique_ptr<Light> light;
        if (v.w > 0.5f)  // 1.0 = spotlight
        {
            if (spotIndex >= positionLines.size())
            {
                std::cerr << "Error: spotlight " << i << " has no matching \"p\" line" << std::endl;
                return false;
            }
            auto spot = std::make_unique<SpotLight>(vec3(v));
            spot->position = vec3(positionLines[spotIndex]);
            spot->cosCutoff = positionLines[spotIndex].w;
            spotIndex++;
            light = std::move(spot);
        }
        else  // 0.0 = directional
        {
            light = std::make_unique<DirectionalLight>(vec3(v));
        }
        light->intensity = vec3(intensityLines[i]);
        scene.lights.push_back(std::move(light));
    }
    if (spotIndex != positionLines.size())
    {
        std::cerr << "Warning: " << positionLines.size() << " \"p\" lines but only " << spotIndex << " spotlights" << std::endl;
    }

    return true;
}

static std::string str(const vec3& v)
{
    std::ostringstream s;
    s << "(" << v.x << ", " << v.y << ", " << v.z << ")";
    return s.str();
}

void printScene(const Scene& scene)
{
    std::cout << "Camera: eye " << str(scene.eye) << " dist " << scene.screenDistance
              << ", up " << str(scene.up) << " h " << scene.screenHeight
              << ", forward " << str(scene.forward) << " w " << scene.screenWidth << std::endl;
    std::cout << "Ambient: " << str(scene.ambient) << std::endl;

    const char* typeNames[] = { "normal", "reflective", "transparent" };
    for (const auto& object : scene.objects)
    {
        const Material& m = object->material;
        if (auto sphere = dynamic_cast<const Sphere*>(object.get()))
        {
            std::cout << "Sphere center " << str(sphere->center) << " r " << sphere->radius;
        }
        else if (auto plane = dynamic_cast<const Plane*>(object.get()))
        {
            std::cout << "Plane  normal " << str(plane->normal) << " d " << plane->d;
        }
        std::cout << "  [" << typeNames[int(m.type)] << "] color " << str(m.color) << " n " << m.shininess << std::endl;
    }

    for (const auto& light : scene.lights)
    {
        if (auto spot = dynamic_cast<const SpotLight*>(light.get()))
        {
            std::cout << "Spot  dir " << str(spot->direction) << " pos " << str(spot->position) << " cos " << spot->cosCutoff;
        }
        else if (auto dir = dynamic_cast<const DirectionalLight*>(light.get()))
        {
            std::cout << "Dir   dir " << str(dir->direction);
        }
        std::cout << "  intensity " << str(light->intensity) << std::endl;
    }
}
