#include "pch.hpp"
#include "OpenGLUtil.hpp"
#include "Engine/Managers/GraphicsManager.hpp"
#include "Engine/Managers/GameManager.hpp"
#include "Engine/Util/GameSettings.hpp"
#include "Engine/Util/Logging.hpp"
#include <GLFW/glfw3.h>
#include <glad/glad.h>
#include <glm/vec4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>
#include <iostream>
#include <stdexcept>
#ifdef CAMENGINE_STARTUP_VERIFICATION
#include "../../../tests/StartupOverrides.hpp"
#define glfwInit startup_fixture::initGlfw
#define glfwCreateWindow startup_fixture::createWindow
#define glfwDestroyWindow startup_fixture::destroyWindow
#define glfwTerminate startup_fixture::terminateGlfw
#define gladLoadGLLoader startup_fixture::loadGl
#endif
namespace gl {
    namespace detail {
        bool g_GLDebugOutput = true;
        bool g_BreakOnError = true;
        bool g_ProfilingEnabled = true;
        std::unordered_map<std::string, timer::TimerQuery> g_TimerQueries;
    }

    namespace
    {
        GLuint quadVAO = 0;
        GLuint quadVBO = 0;
        GLuint cubeVAO = 0;
        GLuint cubeVBO = 0;
        GLFWerrorfun previousErrorCallback = nullptr;
        thread_local unsigned int resourceErrorScopes = 0;

        std::runtime_error glfwFailure(const char* operation)
        {
            const char* description = nullptr;
            glfwGetError(&description);
            return std::runtime_error(fmt::format("{}: {}", operation, description ? description : "no GLFW diagnostic"));
        }

        void createPrimitive(GLuint& vao, GLuint& vbo, const float* vertices, GLsizeiptr size, GLint positionSize)
        {
            const ResourceErrorScope errors;
            const GLuint buffer = uploadStaticBuffer(GL_ARRAY_BUFFER, GL_ARRAY_BUFFER_BINDING, size, vertices,
                                                     "Primitive vertex upload");
            GLuint array = 0;
            GLint previousArray = 0, previousBuffer = 0;
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousArray);
            glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
            glad_glGenVertexArrays(1, &array);
            try
            {
                errors.requireSuccess("Primitive vertex array allocation");
                if (!array)
                    throw std::runtime_error("Could not allocate a primitive vertex array");
                glad_glBindVertexArray(array);
                errors.requireSuccess("Primitive vertex array binding");
                glad_glBindBuffer(GL_ARRAY_BUFFER, buffer);
                const GLsizei stride = (positionSize + 2) * sizeof(float);
                glad_glEnableVertexAttribArray(0);
                glad_glVertexAttribPointer(0, positionSize, GL_FLOAT, GL_FALSE, stride, nullptr);
                glad_glEnableVertexAttribArray(1);
                glad_glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride,
                                          reinterpret_cast<const void*>(positionSize * sizeof(float)));
                glad_glBindVertexArray(previousArray);
                glad_glBindBuffer(GL_ARRAY_BUFFER, previousBuffer);
                errors.requireSuccess("Primitive vertex array setup");
            }
            catch (...)
            {
                glad_glDeleteVertexArrays(1, &array);
                glad_glDeleteBuffers(1, &buffer);
                throw;
            }
            vao = array;
            vbo = buffer;
        }

        void submitBakeDraw(GLuint vao, GLsizei count, GLuint previousArray, const char* stage)
        {
            const ResourceErrorScope errors;
            glad_glDrawBuffer(GL_COLOR_ATTACHMENT0);
            glad_glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glad_glBindVertexArray(vao);
            // Check setup before the draw, then restore the binding before throwing on a rejected draw.
            try
            {
                errors.requireSuccess(stage);
            }
            catch (...)
            {
                glad_glBindVertexArray(previousArray);
                throw;
            }
            glad_glDrawArrays(GL_TRIANGLES, 0, count);
            glad_glBindVertexArray(previousArray);
            errors.requireSuccess(stage);
        }
    }

    ResourceErrorScope::ResourceErrorScope() { ++resourceErrorScopes; }
    ResourceErrorScope::~ResourceErrorScope() { --resourceErrorScopes; }

    void ResourceErrorScope::requireSuccess(const char* operation) const
    {
        if (const auto error = glad_glGetError(); error != GL_NO_ERROR)
        {
            while (glad_glGetError() != GL_NO_ERROR) {}
            throw std::runtime_error(fmt::format("{} failed (OpenGL error 0x{:x})", operation, error));
        }
    }

    GLuint uploadStaticBuffer(GLenum target, GLenum binding, GLsizeiptr size, const void* data, const char* operation)
    {
        const ResourceErrorScope errors;
        GLuint buffer = 0;
        GLint previous = 0;
        glGetIntegerv(binding, &previous);
        glad_glGenBuffers(1, &buffer);
        try
        {
            errors.requireSuccess(operation);
            if (!buffer)
                throw std::runtime_error(fmt::format("{} could not allocate a buffer name", operation));
            glad_glBindBuffer(target, buffer);
            errors.requireSuccess(operation);
            glad_glBufferData(target, size, data, GL_STATIC_DRAW);
            glad_glBindBuffer(target, previous);
            errors.requireSuccess(operation);
            return buffer;
        }
        catch (...)
        {
            if (buffer)
                glad_glDeleteBuffers(1, &buffer);
            throw;
        }
    }

    void init()
    {
        if (GameManager::getGLFWWindow())
            throw std::runtime_error("OpenGL is already initialized");

        LOG_INFO(logging::gGraphicsLogger, "Initializing OpenGL...");
        if (!glfwInit())
            throw glfwFailure("Failed to initialize GLFW");

        GLFWwindow* window = nullptr;
        try
        {
#ifdef _DEBUG
            glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GL_TRUE);
#endif
            glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
            glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
            glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
            glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

            window = glfwCreateWindow(settings::window_width, settings::window_height, "Game Window", nullptr, nullptr);
            if (!window)
                throw glfwFailure("Failed to create GLFW window");

            glfwMakeContextCurrent(window);
            if (glfwGetCurrentContext() != window)
                throw glfwFailure("Failed to make the GLFW context current");
            if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)) || !GLAD_GL_VERSION_4_6)
                throw std::runtime_error("Failed to load OpenGL 4.6 with GLAD");

            const ResourceErrorScope errors;
            glad_glClearColor(0, 0, 0, 0);
            glad_glEnable(GL_DEPTH_TEST);
            glad_glEnable(GL_CULL_FACE);
            glad_glCullFace(GL_BACK);
            glad_glFrontFace(GL_CCW);
            glad_glEnable(GL_BLEND);
            glad_glBlendEquation(GL_FUNC_ADD);
            errors.requireSuccess("Initial OpenGL render state");
        }
        catch (...)
        {
            if (window)
                glfwDestroyWindow(window);
            glfwTerminate();
            throw;
        }

        GameManager::setGLFWWindow(window);
        previousErrorCallback = glfwSetErrorCallback([](int error, const char* description) {
            LOG_ERROR(logging::gGraphicsLogger, "GLFW Error {}: {}", error, description);
        });
        glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
        glfwSwapInterval(0); // Disable vsync

#ifdef _DEBUG
        if (GLAD_GL_VERSION_4_3)
        {
            glEnable(GL_DEBUG_OUTPUT);
            glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            glDebugMessageCallback(detail::debugMessageCallback, nullptr);

            // Configure debug output
            glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_HIGH, 0, nullptr, GL_TRUE);
            glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_MEDIUM, 0, nullptr, GL_TRUE);
            glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_LOW, 0, nullptr, GL_FALSE);
            glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
            // Shader builds report compiler/linker status and logs at the candidate boundary.
            glDebugMessageControl(GL_DEBUG_SOURCE_SHADER_COMPILER, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_FALSE);
        }
#endif

        LOG_INFO(logging::gGraphicsLogger, "OpenGL initialized successfully");
    }

    void shutdown()
    {
        auto* window = GameManager::getGLFWWindow();
        if (!window)
            return;

        LOG_INFO(logging::gGraphicsLogger, "Shutting down OpenGL...");
        glfwMakeContextCurrent(window);
        timer::reset();
        glDeleteVertexArrays(1, &quadVAO);
        glDeleteBuffers(1, &quadVBO);
        glDeleteVertexArrays(1, &cubeVAO);
        glDeleteBuffers(1, &cubeVBO);
        quadVAO = quadVBO = cubeVAO = cubeVBO = 0;
        GameManager::setGLFWWindow(nullptr);
        glfwDestroyWindow(window);
        glfwTerminate();
        glfwSetErrorCallback(previousErrorCallback);
        previousErrorCallback = nullptr;
        LOG_INFO(logging::gGraphicsLogger, "OpenGL shutdown complete");
    }

    namespace timer {
        void begin(const char* name)
        {
#ifdef _DEBUG
            if (!detail::g_ProfilingEnabled) return;

            auto& timer = detail::g_TimerQueries[name];
            if (!timer.startQuery)
            {
                glGenQueries(1, &timer.startQuery);
                glGenQueries(1, &timer.endQuery);
                timer.minDuration = FLT_MAX;
                timer.maxDuration = -FLT_MAX;
                timer.totalDuration = 0;
                timer.sampleCount = 0;
            }
            timer.active = true;
            glQueryCounter(timer.startQuery, GL_TIMESTAMP);
#endif
        }

        void end(const char* name)
        {
#ifdef _DEBUG
            if (!detail::g_ProfilingEnabled) return;

            auto& timer = detail::g_TimerQueries[name];
            if (timer.active)
            {
                glQueryCounter(timer.endQuery, GL_TIMESTAMP);
                timer.active = false;

                GLint64 startTime, endTime;
                glGetQueryObjecti64v(timer.startQuery, GL_QUERY_RESULT, &startTime);
                glGetQueryObjecti64v(timer.endQuery, GL_QUERY_RESULT, &endTime);

                float duration = (endTime - startTime) / 1000000.0f;
                timer.lastDuration = duration;
                timer.minDuration = std::min(timer.minDuration, duration);
                timer.maxDuration = std::max(timer.maxDuration, duration);
                timer.totalDuration += duration;
                timer.sampleCount++;
            }
#endif
        }

        void reset()
        {
#ifdef _DEBUG
            for (auto& [name, timer] : detail::g_TimerQueries)
            {
                if (timer.startQuery)
                {
                    glDeleteQueries(1, &timer.startQuery);
                    glDeleteQueries(1, &timer.endQuery);
                }
            }
            detail::g_TimerQueries.clear();
#endif
        }

        void printResults()
        {
#ifdef _DEBUG
            if (!detail::g_ProfilingEnabled) return;

            for (const auto& [name, timer] : detail::g_TimerQueries)
            {
                if (timer.sampleCount > 0)
                {
                    float avgDuration = timer.totalDuration / timer.sampleCount;
                    std::cout << "GPU Operation '" << name << "' stats:\n"
                        << "  Average: " << avgDuration << "ms\n"
                        << "  Min: " << timer.minDuration << "ms\n"
                        << "  Max: " << timer.maxDuration << "ms\n"
                        << "  Samples: " << timer.sampleCount << std::endl;
                }
            }
#endif
        }

        void enableProfiling(bool enable) 
        { 
            detail::g_ProfilingEnabled = enable; 
        }

        bool isProfilingEnabled() 
        { 
            return detail::g_ProfilingEnabled; 
        }

        float getLastDuration(const char* name)
        {
#ifdef _DEBUG
            if (!detail::g_ProfilingEnabled) return 0.0f;
            auto it = detail::g_TimerQueries.find(name);
            if (it != detail::g_TimerQueries.end())
            {
                return it->second.lastDuration;
            }
#endif
            return 0.0f;
        }
    }

    void validateState(const char* location)
    {
#ifdef _DEBUG
        GLenum error;
        bool hasError = false;
        while ((error = glGetError()) != GL_NO_ERROR)
        {
            LOG_ERROR(logging::gGraphicsLogger, "OpenGL Error at {}: 0x{:x}", location, error);
            hasError = true;
        }

        if (hasError)
        {
            if(detail::g_BreakOnError) {
                ASSERT_LOG(logging::gGraphicsLogger, false, "OpenGL Error occurred! Check logs.");
            }
        }
#endif
    }

    void labelObject(GLenum type, GLuint object, const char* label)
    {
#ifdef _DEBUG
        if (GLAD_GL_VERSION_4_3)
        {
            //glObjectLabel(type, object, -1, label);
        }
#endif
    }

    void enableDebugOutput(bool enable)
    {
        detail::g_GLDebugOutput = enable;
#ifdef _DEBUG
        if (GLAD_GL_VERSION_4_3)
        {
            if (enable)
            {
                glEnable(GL_DEBUG_OUTPUT);
                glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            }
            else
            {
                glDisable(GL_DEBUG_OUTPUT);
                glDisable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            }
        }
#endif
    }

    bool isDebugOutputEnabled()
    {
        return detail::g_GLDebugOutput;
    }

    void setBreakOnError(bool enable)
    {
        detail::g_BreakOnError = enable;
    }

    void beginFrame()
    {
#ifdef _DEBUG
        timer::reset();
#endif
    }

    void endFrame()
    {
#ifdef _DEBUG
        glFinish();
        //timer::printResults();
#endif
    }

    void drawQuad(const char* bakeStage)
    {
        GL_SCOPED_MARKER("DrawQuad");
        if (quadVAO == 0)
        {
            float quadVertices[] = {
                // positions        // texCoords
                -1.0f,  1.0f,  0.0f, 1.0f,
                -1.0f, -1.0f,  0.0f, 0.0f,
                1.0f, -1.0f,  1.0f, 0.0f,

                -1.0f,  1.0f,  0.0f, 1.0f,
                1.0f, -1.0f,  1.0f, 0.0f,
                1.0f,  1.0f,  1.0f, 1.0f
            };
            createPrimitive(quadVAO, quadVBO, quadVertices, sizeof(quadVertices), 2);
        }
        if (bakeStage)
            return submitBakeDraw(quadVAO, 6, 0, bakeStage);
        GL_CHECK(glBindVertexArray(quadVAO));
        GL_CHECK(glDrawArrays(GL_TRIANGLES, 0, 6));
        GL_CHECK(glBindVertexArray(0));
    }

void gl::drawCube(const char* bakeStage)
{
    GL_SCOPED_MARKER("DrawCube");

    // Save GL state
    GLint last_array_buffer, last_vertex_array;
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &last_array_buffer);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &last_vertex_array);
    if (cubeVAO == 0)
    {
        float vertices[] = {
            // positions          // texture coords
            // Back face
            -1.0f,  1.0f, -1.0f,  0.0f, 1.0f,
            -1.0f, -1.0f, -1.0f,  0.0f, 0.0f,
            1.0f, -1.0f, -1.0f,  1.0f, 0.0f,
            1.0f, -1.0f, -1.0f,  1.0f, 0.0f,
            1.0f,  1.0f, -1.0f,  1.0f, 1.0f,
            -1.0f,  1.0f, -1.0f,  0.0f, 1.0f,

            // Left face
            -1.0f, -1.0f,  1.0f,  0.0f, 0.0f,
            -1.0f, -1.0f, -1.0f,  1.0f, 0.0f,
            -1.0f,  1.0f, -1.0f,  1.0f, 1.0f,
            -1.0f,  1.0f, -1.0f,  1.0f, 1.0f,
            -1.0f,  1.0f,  1.0f,  0.0f, 1.0f,
            -1.0f, -1.0f,  1.0f,  0.0f, 0.0f,

            // Right face
            1.0f, -1.0f, -1.0f,  0.0f, 0.0f,
            1.0f, -1.0f,  1.0f,  1.0f, 0.0f,
            1.0f,  1.0f,  1.0f,  1.0f, 1.0f,
            1.0f,  1.0f,  1.0f,  1.0f, 1.0f,
            1.0f,  1.0f, -1.0f,  0.0f, 1.0f,
            1.0f, -1.0f, -1.0f,  0.0f, 0.0f,

            // Front face
            -1.0f, -1.0f,  1.0f,  0.0f, 0.0f,
            -1.0f,  1.0f,  1.0f,  0.0f, 1.0f,
            1.0f,  1.0f,  1.0f,  1.0f, 1.0f,
            1.0f,  1.0f,  1.0f,  1.0f, 1.0f,
            1.0f, -1.0f,  1.0f,  1.0f, 0.0f,
            -1.0f, -1.0f,  1.0f,  0.0f, 0.0f,

            // Top face
            -1.0f,  1.0f, -1.0f,  0.0f, 0.0f,
            1.0f,  1.0f, -1.0f,  1.0f, 0.0f,
            1.0f,  1.0f,  1.0f,  1.0f, 1.0f,
            1.0f,  1.0f,  1.0f,  1.0f, 1.0f,
            -1.0f,  1.0f,  1.0f,  0.0f, 1.0f,
            -1.0f,  1.0f, -1.0f,  0.0f, 0.0f,

            // Bottom face
            -1.0f, -1.0f, -1.0f,  0.0f, 1.0f,
            -1.0f, -1.0f,  1.0f,  0.0f, 0.0f,
            1.0f, -1.0f, -1.0f,  1.0f, 1.0f,
            1.0f, -1.0f, -1.0f,  1.0f, 1.0f,
            -1.0f, -1.0f,  1.0f,  0.0f, 0.0f,
            1.0f, -1.0f,  1.0f,  1.0f, 0.0f
        };
        createPrimitive(cubeVAO, cubeVBO, vertices, sizeof(vertices), 3);
    }

    if (bakeStage)
        return submitBakeDraw(cubeVAO, 36, last_vertex_array, bakeStage);

    // Draw
    GL_CHECK(glBindVertexArray(cubeVAO));
    GL_CHECK(glDrawArrays(GL_TRIANGLES, 0, 36));

    // Restore state
    GL_CHECK(glBindVertexArray(last_vertex_array));
    GL_CHECK(glBindBuffer(GL_ARRAY_BUFFER, last_array_buffer));
}

void gl::checkGLState()
{
    GL_SCOPED_MARKER("CheckGLState");
    GLint maxTextureUnits;
    glGetIntegerv(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS, &maxTextureUnits);

    GLint activeProgram;
    glGetIntegerv(GL_CURRENT_PROGRAM, &activeProgram);
    std::cout << "Active Shader Program: " << activeProgram << "\n";

    GLint activeTexture;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
    std::cout << "Active Texture Unit: " << (activeTexture - GL_TEXTURE0) << "\n";

    GLboolean blendEnabled;
    glGetBooleanv(GL_BLEND, &blendEnabled);
    std::cout << "Blend Enabled: " << (blendEnabled ? "true" : "false") << "\n";

    GLboolean depthTestEnabled;
    glGetBooleanv(GL_DEPTH_TEST, &depthTestEnabled);
    std::cout << "Depth Test Enabled: " << (depthTestEnabled ? "true" : "false") << "\n";

    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    std::cout << "Viewport: [" << viewport[0] << ", " << viewport[1] << ", " 
        << viewport[2] << ", " << viewport[3] << "]\n";

    // Check all texture units
    std::cout << "\nTexture Units State:\n";
    for(int i = 0; i < maxTextureUnits; i++) {
        checkTextureState(i);
    }

    GLint boundFBO;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &boundFBO);
    std::cout << "\nBound Framebuffer: " << boundFBO << "\n";
}

void gl::checkTextureState(unsigned int unit)
{
    GL_SCOPED_MARKER("CheckTextureState");
    GLint activeUnit;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &activeUnit);
    activeUnit -= GL_TEXTURE0;

    GLint boundTexture;
    glActiveTexture(GL_TEXTURE0 + unit);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundTexture);

    GLint compareMode;
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, &compareMode);

    GLint compareFunc;
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, &compareFunc);

    std::cout << "Texture Unit " << unit << " State:\n"
        << "  Bound Texture: " << boundTexture << "\n"
        << "  Compare Mode: " << (compareMode == GL_COMPARE_REF_TO_TEXTURE ? "GL_COMPARE_REF_TO_TEXTURE" : "GL_NONE") << "\n"
        << "  Compare Func: " << compareFunc << "\n";

    // Restore original active texture unit
    glActiveTexture(GL_TEXTURE0 + activeUnit);
}

void framebufferSizeCallback(GLFWwindow* window, int width, int height)
{
	glViewport(0, 0, width, height);
}

void gl::clearBackground()
{
    GL_SCOPED_MARKER("ClearBackground");
    GL_CHECK(glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT));
}

void APIENTRY gl::detail::debugMessageCallback(GLenum source, GLenum type, GLuint id,
                                               GLenum severity, GLsizei length, const GLchar* message, const void* userParam)
{
    if (resourceErrorScopes && type == GL_DEBUG_TYPE_ERROR)
        return;

    // Ignore non-significant error/warning codes
    if (id == 131169 || id == 131185 || id == 131218 || id == 131204) return;

    // Filter out notification severity unless explicitly enabled
    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION && !g_GLDebugOutput) return;

    std::string severityStr;
    spdlog::level::level_enum logLevel = spdlog::level::info;

    switch (severity)
    {
    case GL_DEBUG_SEVERITY_HIGH: 
        severityStr = "HIGH"; 
        logLevel = spdlog::level::critical; 
        break;
    case GL_DEBUG_SEVERITY_MEDIUM: 
        severityStr = "MEDIUM"; 
        logLevel = spdlog::level::warn; 
        break;
    case GL_DEBUG_SEVERITY_LOW: 
        severityStr = "LOW"; 
        logLevel = spdlog::level::debug; 
        break;
    case GL_DEBUG_SEVERITY_NOTIFICATION: 
        severityStr = "NOTIFICATION"; 
        logLevel = spdlog::level::trace; 
        break;
    default: 
        severityStr = "UNKNOWN"; 
        logLevel = spdlog::level::info;
        break;
    }

    logging::gGraphicsLogger->log(logLevel, "OpenGL Debug [{}]: ({}) {}", severityStr, id, message);

    if (severity == GL_DEBUG_SEVERITY_HIGH)
    {
         if(g_BreakOnError) {
            ASSERT_LOG(logging::gGraphicsLogger, false, "High severity OpenGL error occurred! Check logs.");
         }
    }
}
// Define the ScopedTimer and ScopedLabel implementations
gl::ScopedTimer::ScopedTimer(const char* name) : mName(name)
{
#ifdef _DEBUG
    timer::begin(name);
#endif
}

gl::ScopedTimer::~ScopedTimer()
{
#ifdef _DEBUG
    timer::end(mName);
#endif
}

gl::ScopedLabel::ScopedLabel(const char* label)
{
#ifdef _DEBUG
    if (GLAD_GL_VERSION_4_3)
    {
        glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, -1, label);
    }
#endif
}

gl::ScopedLabel::~ScopedLabel()
{
#ifdef _DEBUG
    if (GLAD_GL_VERSION_4_3)
    {
        glPopDebugGroup();
    }
#endif
}
} // namespace gl


