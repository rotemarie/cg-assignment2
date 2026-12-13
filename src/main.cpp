#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <stb/stb_image_write.h>

#include <Debugger.h>
#include <VertexBuffer.h>
#include <VertexBufferLayout.h>
#include <IndexBuffer.h>
#include <VertexArray.h>
#include <Shader.h>
#include <Texture.h>

#include <Scene.h>
#include <RayTracer.h>

#include <filesystem>
#include <iostream>
#include <string>

/* Rendered image size (same as the reference images) */
const int imageWidth = 1000;
const int imageHeight = 1000;

/* Display window size */
const unsigned int windowWidth = 800;
const unsigned int windowHeight = 800;

/* A quad covering the whole window: positions, colors (white = keep texture color), texCoords */
float vertices[] = {
    -1.0f, -1.0f, 0.0f,    1.0f, 1.0f, 1.0f,    0.0f, 0.0f,  // Bottom-left
     1.0f, -1.0f, 0.0f,    1.0f, 1.0f, 1.0f,    1.0f, 0.0f,  // Bottom-right
     1.0f,  1.0f, 0.0f,    1.0f, 1.0f, 1.0f,    1.0f, 1.0f,  // Top-right
    -1.0f,  1.0f, 0.0f,    1.0f, 1.0f, 1.0f,    0.0f, 1.0f,  // Top-left
};

unsigned int indices[] = {
    0, 1, 2,
    2, 3, 0
};

/* Opens a window and shows the image file until the window is closed */
int showImage(const std::string& imagePath)
{
    if (!glfwInit())
    {
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(windowWidth, windowHeight, "Ray Tracer", NULL, NULL);
    if (!window)
    {
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    if (!gladLoadGL())
    {
        std::cout << "Error: failed to load OpenGL functions with GLAD" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwSwapInterval(1);

    /* Scope so the destructors run before glfwTerminate() */
    {
        VertexArray va;
        VertexBuffer vb(vertices, sizeof(vertices));
        IndexBuffer ib(indices, sizeof(indices));

        VertexBufferLayout layout;
        layout.Push<float>(3);  // positions
        layout.Push<float>(3);  // colors
        layout.Push<float>(2);  // texCoords
        va.AddBuffer(vb, layout);

        /* The rendered image becomes the quad's texture (Texture flips it so it appears right side up) */
        Texture texture(imagePath);
        texture.Bind();

        Shader shader("res/shaders/basic.shader");
        shader.Bind();
        glm::vec4 white(1.0f);
        glm::mat4 identity(1.0f);  // the quad is already in screen coordinates, so no transform
        shader.SetUniform4f("u_Color", white);
        shader.SetUniformMat4f("u_MVP", identity);
        shader.SetUniform1i("u_Texture", 0);

        while (!glfwWindowShouldClose(window))
        {
            GLCall(glClearColor(0.0f, 0.0f, 0.0f, 1.0f));
            GLCall(glClear(GL_COLOR_BUFFER_BIT));

            shader.Bind();
            texture.Bind();
            va.Bind();
            ib.Bind();
            GLCall(glDrawElements(GL_TRIANGLES, ib.GetCount(), GL_UNSIGNED_INT, nullptr));

            glfwSwapBuffers(window);
            glfwPollEvents();
        }
    }

    glfwTerminate();
    return 0;
}

/* Usage: ./main [scene.txt] [output.png] [--no-window] [--phase1]   (run from inside the "bin" folder)
   --phase1: fixed camera (2x2 screen at z = 0) instead of the free camera from the scene file
   Default output: results/<scene name>.png */
int main(int argc, char* argv[])
{
    std::string scenePath = "res/scenes/scene1.txt";
    std::string outputPath;
    bool showWindow = true;
    bool phase1 = false;

    int positional = 0;
    for (int k = 1; k < argc; k++)
    {
        std::string arg = argv[k];
        if (arg == "--no-window")   { showWindow = false; }
        else if (arg == "--phase1") { phase1 = true; }
        else if (positional == 0)   { scenePath = arg; positional++; }
        else if (positional == 1)   { outputPath = arg; positional++; }
    }

    // Default: results/scene1.png for res/scenes/scene1.txt
    if (outputPath.empty())
    {
        outputPath = "results/" + std::filesystem::path(scenePath).stem().string() + ".png";
    }

    // Create the output folder if needed (stb doesn't create folders)
    std::filesystem::path outputFolder = std::filesystem::path(outputPath).parent_path();
    if (!outputFolder.empty())
    {
        std::filesystem::create_directories(outputFolder);
    }

    Scene scene;
    if (!loadScene(scenePath, scene))
    {
        return 1;
    }

    RayTracer rayTracer(scene, phase1);
    std::vector<unsigned char> image = rayTracer.render(imageWidth, imageHeight);

    // Last argument is the number of bytes per row (3 bytes per pixel)
    if (!stbi_write_png(outputPath.c_str(), imageWidth, imageHeight, 3, image.data(), imageWidth * 3))
    {
        std::cerr << "Error: failed to write '" << outputPath << "'" << std::endl;
        return 1;
    }
    std::cout << "Rendered " << scenePath << " -> " << outputPath << std::endl;

    if (showWindow)
    {
        return showImage(outputPath);
    }
    return 0;
}
