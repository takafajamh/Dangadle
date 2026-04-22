#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <iostream>
#include <string>

#include "VertexBuffer.hpp"
#include "IndexBuffer.hpp"
#include "VertexArray.hpp"
#include "Shader.hpp"
#include "Renderer.hpp"
#include "Texture.hpp"


//ERROR HANDLING for Debug
/*
So I am using Debug Callback, and not glGetError()
thus I can't see the lines where those break
but I don't need to write everywhere - "CHECKFORERRORS(Command)"
so It should be alright now
But rememver that you can do it that way
https://youtu.be/FBbPWSOQ0-w?si=cgzRtVvcLc-tkjI-&t=925
For future reference
*/


void APIENTRY OpenGLDebugCallback(GLenum source, GLenum type, GLuint id, GLenum severity,
    GLsizei length, const GLchar* message, const void* userParam)
{
    // Print out the debug message
    std::cout << "OpenGL Debug Message:\n";
    std::cout << "Source: " << source << "\n";
    std::cout << "Type: " << type << "\n";
    std::cout << "ID: " << id << "\n";
    std::cout << "Severity: " << severity << "\n";
    std::cout << "Message: " << message << "\n";
    std::cout << std::endl;
    __debugbreak();

}

void initOpenGLDebug()
{
    // Check if the OpenGL context supports debug output

    std::cout << "OpenGL Debugging enabled\n";
    glEnable(GL_DEBUG_OUTPUT); // Enable synchronous debug output
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);

    // Register the debug callback
    glDebugMessageCallback(OpenGLDebugCallback, nullptr);

    // Optionally: Disable lower severity notifications
    //    glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);


}




int main(void)
{
    GLFWwindow* window;

    /* Initialize the library */
    if (!glfwInit())
        return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    /* Create a windowed mode window and its OpenGL context */
    window = glfwCreateWindow(660, 660, "Hello World", NULL, NULL);
    if (!window)
    {
        glfwTerminate();
        return -1;
    }


    /* Make the window's context current */
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (glewInit() != GLEW_OK)
    {
        std::cout << "Upsi dupsi mini mani" << std::endl;
    }

    std::cout << glGetString(GL_VERSION) << std::endl;

    initOpenGLDebug();


    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_BLEND);


    float positions[16] =
    {
       -0.5f,  -0.5f, 0.0f, 0.0f,
        0.5f,  -0.5f, 1.0f, 0.0f,
        0.5f,   0.5f, 1.0f, 1.0f,
       -0.5f,   0.5f, 0.0f, 1.0f
    };

    unsigned int indices[] =
    {
        0,1,2,
        2,3,0
    };




    VertexArray va;
    VertexBuffer vb(positions, 4 * 4 * sizeof(float));

    VertexBufferLayout layout;
    layout.Push<float>(2);
    layout.Push<float>(2);
    va.AddBuffer(vb, layout);

    IndexBuffer ib(indices, 6);
 
    
    Shader shader("res/shaders/Basic.shader");
    shader.Bind();

    shader.SetUniform4f("u_Color", 1, 0.2f, 0.3f, 1.0f);
    
    Renderer renderer;
    
    Texture texture("GPX/a.png");
    texture.Bind();
    shader.SetUniform1i("u_Texture", 0);


    va.Unbind();
    shader.Unbind();
    vb.Unbind();
    ib.Unbind();



    float r = 0;
    float b = 0;
    float g = 0;

    float rIncrement = 0.02f;
    float bIncrement = 0.01f;
    float gIncrement = 0.005f;

    /* Loop until the user closes the window */
    while (!glfwWindowShouldClose(window))
    {
        /* Render here */
        
        renderer.Clear();

        r += rIncrement;
        b += bIncrement;
        g += gIncrement;

        if (r > 1.0)
            rIncrement = -0.02f;
        if (r < 0)
            rIncrement = 0.02f;

        if (b > 1.0)
            bIncrement = -0.01f;
        if (b < 0)
            bIncrement = 0.01f;

        if (g > 1.0)
            gIncrement = -0.005f;
        if (g < 0)
            gIncrement = 0.005f;
        


        shader.Bind();
        shader.SetUniform4f("u_Color", r, g, b, 1.0f);


        renderer.Draw(va, ib, shader);
            
        /* Swap front and back buffers */
        glfwSwapBuffers(window);

        /* Poll for and process events */
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
