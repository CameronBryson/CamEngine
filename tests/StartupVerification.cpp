#include "pch.hpp"
#include "Verification.hpp"
#include "StartupOverrides.hpp"
#include "ImGuiDeviceProbe.hpp"

#include "Engine/Graphics/FrameBuffer.hpp"
#include "Engine/Graphics/UniformStructs.hpp"
#include "Engine/Managers/GameManager.hpp"
#include "Engine/Managers/GraphicsManager.hpp"
#include "Engine/Scenes/BaseScene.hpp"
#include "Engine/Util/OpenGLUtil.hpp"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <limits>

namespace
{
	enum class Failure { None, Glfw, Window, Glad, RenderState, ImGuiGlfw, ImGuiOpenGl };
	Failure failure = Failure::None;
	bool probeImGuiDevice = false;
	startup_fixture::ImGuiDeviceFailure deviceFailure = startup_fixture::ImGuiDeviceFailure::None;
	int windowCreates = 0;
	int windowDestroys = 0;
	int terminations = 0;
	bool destroyedWithCurrentContext = false;
	PFNGLGETERRORPROC driverGetError = nullptr;
	PFNGLTEXIMAGE2DPROC driverTexImage = nullptr;

	GLenum APIENTRY rejectUpload()
	{
		glad_glGetError = driverGetError;
		return GL_OUT_OF_MEMORY;
	}
	void APIENTRY rejectAfterTextureUpload(GLenum target, GLint level, GLint format, GLsizei width,
										  GLsizei height, GLint border, GLenum channels, GLenum type, const void* data)
	{
		glad_glTexImage2D = driverTexImage;
		driverTexImage(target, level, format, width, height, border, channels, type, data);
		glad_glGetError = rejectUpload;
	}

	PFNGLENABLEPROC driverEnable = nullptr;
	void APIENTRY rejectEnable(GLenum)
	{
		glad_glEnable = driverEnable;
		driverEnable(GL_TEXTURE_2D); // Invalid capability in the core profile.
	}

	PFNGLCREATESHADERPROC driverCreateShader = nullptr;
	GLuint APIENTRY rejectShader(GLenum)
	{
		glad_glCreateShader = driverCreateShader;
		return driverCreateShader(GL_TEXTURE_2D);
	}

	PFNGLUNIFORM1FPROC driverUniform = nullptr;
	void APIENTRY rejectRoughness(GLint, GLfloat value)
	{
		glad_glUniform1f = driverUniform;
		driverUniform(-2, value); // Only -1 is a legal inactive location.
	}

	class DriverRejection
	{
	public:
		DriverRejection(GLenum bufferTarget, int drawNumber) : mBufferTarget(bufferTarget), mDrawNumber(drawNumber)
		{
			active = this;
			glad_glBufferData = bufferData;
			glad_glDrawArrays = drawArrays;
		}

		~DriverRejection()
		{
			glad_glBufferData = mBufferData;
			glad_glDrawArrays = mDrawArrays;
			active = nullptr;
		}

		void verifyBufferReleased() const
		{
			require(mRejectedBuffer != 0 && !glIsBuffer(mRejectedBuffer) &&
					glfwGetCurrentContext() == GameManager::getGLFWWindow(),
					"A rejected mesh buffer must be deleted before returning with its context current");
		}

		void verifyDrawRejected() const
		{
			require(mDraws == mDrawNumber, "An environment bake must stop at the rejected draw");
		}

	private:
		static void APIENTRY bufferData(GLenum target, GLsizeiptr size, const void* data, GLenum usage)
		{
			if (target == active->mBufferTarget && !active->mRejectedBuffer)
			{
				GLint binding = 0;
				glad_glGetIntegerv(target == GL_ARRAY_BUFFER ? GL_ARRAY_BUFFER_BINDING : GL_COPY_WRITE_BUFFER_BINDING, &binding);
				active->mRejectedBuffer = static_cast<GLuint>(binding);
				usage = GL_TEXTURE_2D;
			}
			active->mBufferData(target, size, data, usage);
		}

		static void APIENTRY drawArrays(GLenum mode, GLint first, GLsizei count)
		{
			if (++active->mDraws == active->mDrawNumber)
				mode = GL_TEXTURE_2D;
			active->mDrawArrays(mode, first, count);
		}

		static inline DriverRejection* active = nullptr;
		PFNGLBUFFERDATAPROC mBufferData = glad_glBufferData;
		PFNGLDRAWARRAYSPROC mDrawArrays = glad_glDrawArrays;
		GLenum mBufferTarget;
		int mDrawNumber;
		int mDraws = 0;
		GLuint mRejectedBuffer = 0;
	};

	GLenum startupRejectedBuffer = 0;
	int startupRejectedDraw = 0;
	std::unique_ptr<DriverRejection> startupRejection;

	class FramebufferProbe
	{
	public:
		explicit FramebufferProbe(int failCheck) : mFailCheck(failCheck)
		{
			active = this;
			glad_glCheckFramebufferStatus = check;
			glad_glGenFramebuffers = generate;
			glad_glDeleteFramebuffers = destroy;
			glad_glGenTextures = generateTextures;
			glad_glDeleteTextures = destroyTextures;
		}

		~FramebufferProbe()
		{
			glad_glCheckFramebufferStatus = mCheck;
			glad_glGenFramebuffers = mGenerate;
			glad_glDeleteFramebuffers = mDestroy;
			glad_glGenTextures = mGenerateTextures;
			glad_glDeleteTextures = mDestroyTextures;
			active = nullptr;
		}

		void verifyCleanup(size_t minimumFramebuffers, size_t minimumTextures)
		{
			std::ranges::sort(mGenerated);
			std::ranges::sort(mDeleted);
			std::ranges::sort(mTexturesGenerated);
			std::ranges::sort(mTexturesDeleted);
			require(mChecks >= mFailCheck && mGenerated.size() >= minimumFramebuffers && mDeleted == mGenerated &&
					mTexturesGenerated.size() >= minimumTextures && mTexturesDeleted == mTexturesGenerated &&
					mDeletedWithContext, "Framebuffer and texture acquisitions must unwind exactly once with the context current");
		}

	private:
		static GLenum APIENTRY check(GLenum target)
		{
			if (++active->mChecks == active->mFailCheck)
				return GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT;
			return active->mCheck(target);
		}
		static void APIENTRY generate(GLsizei count, GLuint* names)
		{
			active->mGenerate(count, names);
			active->mGenerated.insert(active->mGenerated.end(), names, names + count);
		}
		static void APIENTRY destroy(GLsizei count, const GLuint* names)
		{
			active->mDeletedWithContext &= glfwGetCurrentContext() == GameManager::getGLFWWindow();
			active->mDeleted.insert(active->mDeleted.end(), names, names + count);
			active->mDestroy(count, names);
		}
		static void APIENTRY generateTextures(GLsizei count, GLuint* names)
		{
			active->mGenerateTextures(count, names);
			active->mTexturesGenerated.insert(active->mTexturesGenerated.end(), names, names + count);
		}
		static void APIENTRY destroyTextures(GLsizei count, const GLuint* names)
		{
			active->mDeletedWithContext &= glfwGetCurrentContext() == GameManager::getGLFWWindow();
			active->mTexturesDeleted.insert(active->mTexturesDeleted.end(), names, names + count);
			active->mDestroyTextures(count, names);
		}

		static inline FramebufferProbe* active = nullptr;
		PFNGLCHECKFRAMEBUFFERSTATUSPROC mCheck = glad_glCheckFramebufferStatus;
		PFNGLGENFRAMEBUFFERSPROC mGenerate = glad_glGenFramebuffers;
		PFNGLDELETEFRAMEBUFFERSPROC mDestroy = glad_glDeleteFramebuffers;
		PFNGLGENTEXTURESPROC mGenerateTextures = glad_glGenTextures;
		PFNGLDELETETEXTURESPROC mDestroyTextures = glad_glDeleteTextures;
		int mFailCheck;
		int mChecks = 0;
		bool mDeletedWithContext = true;
		std::vector<GLuint> mGenerated;
		std::vector<GLuint> mDeleted;
		std::vector<GLuint> mTexturesGenerated;
		std::vector<GLuint> mTexturesDeleted;
	};

	enum class SceneFault { CameraStorage, LightBinding, Shadow, Cube, Color, Attachment, Noise };

	// Keep the production callback active and let the driver reject one bad argument.
	class SceneProbe
	{
	public:
		explicit SceneProbe(SceneFault fault) : mFault(fault)
		{
			active = this;
			glad_glGenBuffers = generate;
			glad_glDeleteBuffers = destroy;
			glad_glBufferData = storage;
			glad_glBindBufferBase = bindBase;
			glad_glTexImage2D = texture;
			glad_glFramebufferTexture2D = attach;
		}

		~SceneProbe()
		{
			glad_glGenBuffers = mGenerate;
			glad_glDeleteBuffers = mDestroy;
			glad_glBufferData = mStorage;
			glad_glBindBufferBase = mBindBase;
			glad_glTexImage2D = mTexture;
			glad_glFramebufferTexture2D = mAttach;
			active = nullptr;
		}

		void verify()
		{
			std::ranges::sort(mGenerated);
			std::ranges::sort(mDeleted);
			require(mInjected && mWithContext && mGenerated == mDeleted &&
					mGenerated.size() == (mFault == SceneFault::CameraStorage ? 1u : 2u),
					"Failed scene must release each UBO once with its own context current");
			mTargets.verifyCleanup(0, 0);
			require(glad_glGetError() == GL_NO_ERROR, "Failed scene left a pending OpenGL error");
		}

	private:
		bool inject(SceneFault fault)
		{
			if (mInjected || mFault != fault)
				return false;
			mInjected = true;
			return true;
		}

		static void APIENTRY generate(GLsizei count, GLuint* names)
		{
			active->mGenerate(count, names);
			active->mGenerated.insert(active->mGenerated.end(), names, names + count);
		}

		static void APIENTRY destroy(GLsizei count, const GLuint* names)
		{
			active->mWithContext &= glfwGetCurrentContext() == GameManager::getGLFWWindow();
			active->mDeleted.insert(active->mDeleted.end(), names, names + count);
			active->mDestroy(count, names);
		}

		static void APIENTRY storage(GLenum target, GLsizeiptr size, const void* data, GLenum usage)
		{
			if (target == GL_UNIFORM_BUFFER && size == sizeof(CameraData) && active->inject(SceneFault::CameraStorage))
				usage = GL_TEXTURE_2D;
			active->mStorage(target, size, data, usage);
		}

		static void APIENTRY bindBase(GLenum target, GLuint index, GLuint buffer)
		{
			if (target == GL_UNIFORM_BUFFER && index == LIGHT_BINDING && active->inject(SceneFault::LightBinding))
				index = std::numeric_limits<GLuint>::max();
			active->mBindBase(target, index, buffer);
		}

		static void APIENTRY texture(GLenum target, GLint level, GLint internal, GLsizei width, GLsizei height,
									 GLint border, GLenum format, GLenum type, const void* data)
		{
			if ((target == GL_TEXTURE_2D && internal == GL_DEPTH_COMPONENT32F && active->inject(SceneFault::Shadow)) ||
				(target == GL_TEXTURE_CUBE_MAP_NEGATIVE_Z && active->inject(SceneFault::Cube)) ||
				(internal == GL_RGBA8 && active->inject(SceneFault::Color)) ||
				(internal == GL_RGB16F && data && active->inject(SceneFault::Noise)))
				width = -1;
			active->mTexture(target, level, internal, width, height, border, format, type, data);
		}

		static void APIENTRY attach(GLenum target, GLenum point, GLenum textureTarget, GLuint texture, GLint level)
		{
			if (point == GL_COLOR_ATTACHMENT1 && active->inject(SceneFault::Attachment))
				level = -1;
			active->mAttach(target, point, textureTarget, texture, level);
		}

		static inline SceneProbe* active = nullptr;
		FramebufferProbe mTargets{ 0 };
		PFNGLGENBUFFERSPROC mGenerate = glad_glGenBuffers;
		PFNGLDELETEBUFFERSPROC mDestroy = glad_glDeleteBuffers;
		PFNGLBUFFERDATAPROC mStorage = glad_glBufferData;
		PFNGLBINDBUFFERBASEPROC mBindBase = glad_glBindBufferBase;
		PFNGLTEXIMAGE2DPROC mTexture = glad_glTexImage2D;
		PFNGLFRAMEBUFFERTEXTURE2DPROC mAttach = glad_glFramebufferTexture2D;
		SceneFault mFault;
		bool mInjected = false;
		bool mWithContext = true;
		std::vector<GLuint> mGenerated, mDeleted;
	};

	struct Shutdown
	{
		~Shutdown() { GameManager::finalShutdown(); }
	};

	template <typename Operation>
	void requireFailure(Operation operation, std::string_view diagnostic)
	{
		try
		{
			operation();
		}
		catch (const std::runtime_error& error)
		{
			require(std::string_view(error.what()).find(diagnostic) != std::string_view::npos, error.what());
			std::cout << "Rejected: " << error.what() << '\n';
			return;
		}
		throw std::runtime_error("Expected failure: " + std::string(diagnostic));
	}

	class TransitionScene : public BaseScene
	{
	public:
		void render(float) override { ImGui::EndFrame(); }
	};

	class ClosingScene : public BaseScene
	{
	public:
		void lateInit() override { glfwSetWindowShouldClose(GameManager::getGLFWWindow(), GLFW_TRUE); }
	};

	class RejectedScene : public BaseScene
	{
	public:
		void lateInit() override { throw std::runtime_error("replacement scene fixture"); }
	};

	void write(const std::filesystem::path& path, std::string_view data)
	{
		std::ofstream out(path, std::ios::binary | std::ios::trunc);
		out.write(data.data(), static_cast<std::streamsize>(data.size()));
		require(static_cast<bool>(out), "Write admission fixture");
	}

	void verifyMaterialFallback(const std::filesystem::path& directory, const std::shared_ptr<Texture>& image)
	{
		const auto vertex = directory / "fallback.vert";
		const auto fragment = directory / "fallback.frag";
		write(vertex, R"(#version 460 core
layout(location=0) in vec3 position;
uniform mat4 model;
void main() { gl_Position = model * vec4(position, 1.0); }
)");
		write(fragment, R"(#version 460 core
struct Material { vec4 albedo; bool hasAlbedoMap; };
uniform Material material;
uniform sampler2D albedoMap;
out vec4 color;
void main() { color = material.hasAlbedoMap ? texture(albedoMap, vec2(0.15, 0.20)) : material.albedo; }
)");
		auto shader = std::make_shared<Shader>(vertex, fragment);
		require(shader->getID() != 0, "Fallback fixture shader links");
		auto mapped = std::make_shared<Material>();
		mapped->setAlbedoTexture(image);
		std::vector<Vertex> triangle(3);
		triangle[0].position = { -1, -1, 0 };
		triangle[1].position = {  1, -1, 0 };
		triangle[2].position = {  0,  1, 0 };
		Mesh textured(triangle, { 0, 1, 2 }, mapped);
		Mesh missing(std::move(triangle), { 0, 1, 2 }, nullptr);
		FrameBuffer target(4, 4, { { FrameBufferAttachmentType::Color, FrameBufferTextureFormat::RGBA8 } });
		target.bind();
		const auto draw = [](const Mesh& mesh, const std::shared_ptr<Shader>& pass) {
			mesh.draw(pass, glm::mat4(1.0f), true);
			std::array<unsigned char, 4> pixel{};
			glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
			return pixel;
		};
		const auto before = draw(missing, shader);
		const auto withMap = draw(textured, shader);
		image->bind(0);
		const auto after = draw(missing, shader);
		GLint albedoBinding = -1;
		glActiveTexture(GL_TEXTURE0);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &albedoBinding);
		const std::array<unsigned char, 4> expected = { 204, 204, 204, 255 };
		require(before == expected && after == expected && withMap != expected && albedoBinding == 0,
				"Material fallback must overwrite prior uniforms and clear an absent map binding");
		glUseProgram(0);
		FrameBuffer::unbind();
	}
}

namespace startup_fixture
{
	int initGlfw() { return failure == Failure::Glfw ? GLFW_FALSE : glfwInit(); }

	GLFWwindow* createWindow(int width, int height, const char* title, GLFWmonitor* monitor, GLFWwindow* share)
	{
		if (failure == Failure::Window)
			return nullptr;
		glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
		auto* window = glfwCreateWindow(width, height, title, monitor, share);
		windowCreates += window != nullptr;
		return window;
	}

	void destroyWindow(GLFWwindow* window)
	{
		++windowDestroys;
		destroyedWithCurrentContext = glfwGetCurrentContext() == window;
		glfwDestroyWindow(window);
	}

	void terminateGlfw()
	{
		++terminations;
		glfwTerminate();
	}

	int loadGl(GLADloadproc loader)
	{
		const int loaded = failure == Failure::Glad ? 0 : gladLoadGLLoader(loader);
		if (loaded && failure == Failure::RenderState)
		{
			driverEnable = glad_glEnable;
			glad_glEnable = rejectEnable;
		}
		if (loaded && (startupRejectedBuffer || startupRejectedDraw))
			startupRejection = std::make_unique<DriverRejection>(startupRejectedBuffer, startupRejectedDraw);
		return loaded;
	}
	bool initImGuiGlfw(GLFWwindow* window, bool installCallbacks)
	{
		return failure != Failure::ImGuiGlfw && ImGui_ImplGlfw_InitForOpenGL(window, installCallbacks);
	}
	bool initImGuiOpenGl(const char* glslVersion)
	{
		const bool initialized = failure != Failure::ImGuiOpenGl && ImGui_ImplOpenGL3_Init(glslVersion);
		if (initialized && probeImGuiDevice)
			installImGuiDeviceProbe(deviceFailure);
		return initialized;
	}
}

void verifyStartup()
{
	const Shutdown shutdown;
	failure = Failure::Glfw;
	requireFailure(gl::init, "initialize GLFW");
	require(!GameManager::getGLFWWindow() && windowCreates == 0 && terminations == 0, "GLFW init failed before acquisition");
	failure = Failure::Window;
	requireFailure(gl::init, "create GLFW window");
	require(!GameManager::getGLFWWindow() && windowCreates == 0 && terminations == 1, "Window creation failure terminates GLFW");
	failure = Failure::Glad;
	requireFailure(gl::init, "with GLAD");
	GameManager::finalShutdown();
	require(!GameManager::getGLFWWindow() && windowCreates == 1 && windowDestroys == 1 && terminations == 2 && destroyedWithCurrentContext,
			"GLAD failure releases the unpublished window exactly once");

	failure = Failure::None;
	gl::init();
	auto* window = GameManager::getGLFWWindow();
	const GLFWkeyfun sentinel = [](GLFWwindow*, int, int, int, int) {};
	glfwSetKeyCallback(window, sentinel);
	const auto checkSceneCleanup = [&] {
		const auto callback = glfwSetKeyCallback(window, sentinel);
		require(!GameManager::mCurrentScene && !ImGui::GetCurrentContext() && callback == sentinel &&
				glfwGetCurrentContext() == window, "Failed scene clears the context and restores the original input callback");
	};
	for (const auto backend : { Failure::ImGuiGlfw, Failure::ImGuiOpenGl })
	{
		failure = backend;
		GameManager::mCurrentScene = std::make_unique<BaseScene>();
		requireFailure(GameManager::init, backend == Failure::ImGuiGlfw ? "ImGui GLFW backend" : "ImGui OpenGL backend");
		checkSceneCleanup();
	}
	failure = Failure::None;
	using startup_fixture::ImGuiDeviceFailure;
	probeImGuiDevice = true;
	for (const auto injection : { ImGuiDeviceFailure::Compile, ImGuiDeviceFailure::Link, ImGuiDeviceFailure::FontUpload })
	{
		deviceFailure = injection;
		GameManager::mCurrentScene = std::make_unique<BaseScene>();
		requireFailure(GameManager::init, "Failed to create ImGui OpenGL device objects");
		startup_fixture::verifyImGuiDeviceProbe(injection);
		checkSceneCleanup();
		require(glGetError() == GL_NO_ERROR, "ImGui failure leaves no pending GL error");
	}
	deviceFailure = ImGuiDeviceFailure::None;
	GameManager::mCurrentScene = std::make_unique<TransitionScene>();
	GameManager::init();
	startup_fixture::verifyImGuiDeviceProbe(deviceFailure); // Linked before beginFrame.
	require(ImGui::GetIO().Fonts->TexID != 0, "Successful retry acquired the font texture before beginFrame");
	GameManager::beginInputFrame();
	ImGui::EndFrame();
	GameManager::shutdown();
	checkSceneCleanup();
	probeImGuiDevice = false;

	for (const auto& [fault, diagnostic] : std::array<std::pair<SceneFault, const char*>, 7>{ {
		{ SceneFault::CameraStorage, "Uniform buffer storage failed" },
		{ SceneFault::LightBinding, "Uniform buffer indexed binding failed" },
		{ SceneFault::Shadow, "Directional Shadow FBO': Attachment storage failed" },
		{ SceneFault::Cube, "Point Shadow FBO': Depth cubemap storage failed" },
		{ SceneFault::Color, "G-Buffer FBO': Attachment storage failed" },
		{ SceneFault::Attachment, "G-Buffer FBO': Framebuffer texture attachment failed" },
		{ SceneFault::Noise, "SSAO noise texture storage failed" }
	} })
	{
		SceneProbe probe(fault);
		GameManager::mCurrentScene = std::make_unique<BaseScene>();
		requireFailure(GameManager::init, diagnostic);
		checkSceneCleanup();
		probe.verify();
	}
	GameManager::mCurrentScene = std::make_unique<TransitionScene>();
	GameManager::init();
	for (const auto& [index, bytes] : std::array<std::pair<GLuint, GLint>, 2>{ {
		{ CAMERA_BINDING, sizeof(CameraData) }, { LIGHT_BINDING, sizeof(LightData) }
	} })
	{
		GLint buffer = 0, size = 0;
		glGetIntegeri_v(GL_UNIFORM_BUFFER_BINDING, index, &buffer);
		require(buffer != 0, "Retry must restore both indexed UBO bindings");
		glGetNamedBufferParameteriv(buffer, GL_BUFFER_SIZE, &size);
		require(size == bytes, "Retry must restore full UBO storage");
	}
	GameManager::beginInputFrame();
	ImGui::EndFrame();
	GameManager::shutdown();
	checkSceneCleanup();
	std::cout << "Renderer storage rejection, cleanup and retry PASS\n";

	for (const int target : { 1, 8 })
	{
		FramebufferProbe probe(target);
		GameManager::mCurrentScene = std::make_unique<BaseScene>();
		requireFailure(GameManager::init, "Incomplete framebuffer");
		probe.verifyCleanup(target, target);
		checkSceneCleanup();
	}
	GameManager::mCurrentScene = std::make_unique<TransitionScene>();
	GameManager::init();
	GameManager::loadScene<ClosingScene>();
	GameManager::gameLoop();
	require(dynamic_cast<ClosingScene*>(GameManager::mCurrentScene.get()) && ImGui::GetCurrentContext(),
			"Loop activates the replacement scene after releasing the previous backend");
	GameManager::shutdown();
	checkSceneCleanup();

	glfwSetWindowShouldClose(window, GLFW_FALSE);
	GameManager::mCurrentScene = std::make_unique<TransitionScene>();
	GameManager::init();
	GameManager::loadScene<RejectedScene>();
	requireFailure(GameManager::gameLoop, "replacement scene fixture");
	checkSceneCleanup();
	GameManager::finalShutdown();
	GameManager::finalShutdown();
	require(!GameManager::getGLFWWindow() && !GameManager::mGraphicsManager && !GameManager::mPendingScene &&
			windowCreates == 2 && windowDestroys == 2 && terminations == 3 && destroyedWithCurrentContext,
			"Repeated shutdown clears ownership without releasing the window twice");

	failure = Failure::RenderState;
	requireFailure(gl::init, "Initial OpenGL render state failed");
	require(!GameManager::getGLFWWindow() && windowCreates == 3 && windowDestroys == 3 &&
			terminations == 4 && destroyedWithCurrentContext, "Failed render state releases its unpublished window");
	failure = Failure::None;
	startupRejectedBuffer = GL_ARRAY_BUFFER;
	requireFailure(GameManager::firstInit, "Mesh vertex upload failed");
	startupRejection->verifyBufferReleased();
	require(!GameManager::mGraphicsManager, "Rejected required mesh leaves the startup registry unpublished");
	startupRejection.reset();
	startupRejectedBuffer = 0;
	GameManager::finalShutdown();
	require(!GameManager::getGLFWWindow() && destroyedWithCurrentContext, "Rejected required mesh unwinds the window");

	startupRejectedDraw = 43;
	requireFailure(GameManager::firstInit, "BRDF bake draw failed");
	startupRejection->verifyDrawRejected();
	require(!GameManager::mGraphicsManager, "Rejected BRDF draw leaves the startup registry unpublished");
	startupRejection.reset();
	startupRejectedDraw = 0;
	GameManager::finalShutdown();
	require(!GameManager::getGLFWWindow() && destroyedWithCurrentContext, "Rejected required environment unwinds the window");
	std::cout << "Startup fixtures PASS\n";
}

void verifyAdmission(const std::filesystem::path& shaders, const std::filesystem::path& modelFile)
{
	const Shutdown shutdown;
	gl::init();
	GraphicsManager graphics;
	const auto modelPath = modelFile.string();
	const auto modelWithSuffix = modelPath + ".unreadable";
	require(graphics.loadModel(std::string_view(modelWithSuffix).substr(0, modelPath.size()), "substring") != nullptr,
			"Model import must use the exact view length");
	const auto directory = std::filesystem::absolute("r05-admission");
	std::filesystem::create_directories(directory);
	const auto model = directory / "retry.gltf";
	write(model, R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{}]})");
	require(!graphics.loadModel(model.string(), "retry") && !graphics.getModel("retry"), "Empty model is not cached");
	const auto lines = directory / "lines.obj";
	write(lines, "v 0 0 0\nv 1 0 0\nl 1 2\n");
	require(!graphics.loadModel(lines.string(), "lines") && !graphics.getModel("lines"), "Line-only model has no usable triangles");
	const auto truncated = directory / "truncated.gltf";
	write(truncated, R"({"asset":{"version":"2.0"},"buffers":[{"uri":"truncated.bin","byteLength":36}],"bufferViews":[{"buffer":0,"byteLength":36}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]}],"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],"nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})");
	write(directory / "truncated.bin", "x");
	require(!graphics.loadModel(truncated.string(), "truncated") && !graphics.getModel("truncated"), "Truncated model buffer is rejected");
	std::filesystem::copy_file(modelFile, model, std::filesystem::copy_options::overwrite_existing);
	require(graphics.loadModel(model.string(), "retry") != nullptr, "A valid import can reuse the failed model name");
	for (const GLenum target : { GL_ARRAY_BUFFER, GL_COPY_WRITE_BUFFER })
	{
		std::string reason;
		{
			DriverRejection probe(target, 0);
			require(!graphics.loadModel(model.string(), "gpu-retry", &reason) && !graphics.getModel("gpu-retry"),
					"A driver-rejected mesh upload cannot publish a model");
			probe.verifyBufferReleased();
		}
		require(reason.find(target == GL_ARRAY_BUFFER ? "Mesh vertex upload" : "Mesh index upload") != std::string::npos,
				"Model rejection must name the failed GPU upload");
		std::cout << "Rejected: " << reason << '\n';
	}
	GLuint unrelatedVao = 0, unrelatedEbo = 0;
	glCreateVertexArrays(1, &unrelatedVao);
	glCreateBuffers(1, &unrelatedEbo);
	glVertexArrayElementBuffer(unrelatedVao, unrelatedEbo);
	glBindVertexArray(unrelatedVao);
	const auto gpuRetry = graphics.loadModel(model.string(), "gpu-retry");
	GLint boundVao = 0, boundEbo = 0;
	glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &boundVao);
	glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &boundEbo);
	glBindVertexArray(0);
	glDeleteVertexArrays(1, &unrelatedVao);
	glDeleteBuffers(1, &unrelatedEbo);
	require(gpuRetry && gpuRetry->getMeshes().size() == 1 && static_cast<GLuint>(boundVao) == unrelatedVao &&
			static_cast<GLuint>(boundEbo) == unrelatedEbo,
			"A repaired mesh upload can reuse the key without changing an unrelated VAO or its element binding");
	const auto optional = directory / "optional.obj";
	write(directory / "optional.mtl", "newmtl optional-map\nKd 0.2 0.4 0.6\nmap_Kd absent.png\n");
	write(optional, "mtllib optional.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl optional-map\nf 1 2 3\n");
	const auto optionalModel = graphics.loadModel(optional.string(), "optional-map");
	require(optionalModel && optionalModel->getMeshes().size() == 1, "An absent optional texture keeps the usable model");
	const auto material = optionalModel->getMeshes().front().mesh->getMaterial();
	require(material && !material->getAlbedoTexture() && nearlyEqual(material->getAlbedo().g, 0.4f),
			"An absent optional map leaves the imported material factor available");

	const auto file = (directory / "retry-odd-width.tga").string();
	std::filesystem::remove(file);
	require(!graphics.loadTexture(file, aiTextureType_DIFFUSE), "Missing disk texture returns failure");
	write(file, "not an image");
	require(!graphics.loadTexture(file, aiTextureType_DIFFUSE) && !graphics.getTexture(file), "Corrupt disk texture is not cached");
	// 1x2 top-down 24-bit raw TGA (BGR pixels -> RGB 0x11,0x22,0x33 and 0x44,0x55,0x66).
	std::string rgb(18, '\0');
	rgb[2] = 2;
	rgb[12] = 1;
	rgb[14] = 2;
	rgb[16] = 24;
	rgb[17] = 0x20;
	rgb += std::string("\x33\x22\x11\x66\x55\x44", 6);
	write(file, rgb);
	{
		FramebufferProbe probe(0);
		driverGetError = glad_glGetError;
		driverTexImage = glad_glTexImage2D;
		glad_glTexImage2D = rejectAfterTextureUpload;
		require(!graphics.loadTexture(file, aiTextureType_DIFFUSE) && !graphics.getTexture(file),
				"A driver-rejected upload cannot publish a texture");
		probe.verifyCleanup(0, 1);
	}
	const auto image = graphics.loadTexture(file, aiTextureType_DIFFUSE);
	require(image && image->isLoaded() && image->getWidth() == 1 && image->getHeight() == 2, "Repaired image gets valid storage");
	const std::string textureWithSuffix = file + ".unreadable";
	GLuint unpackBuffer = 0;
	glCreateBuffers(1, &unpackBuffer);
	glBindBuffer(GL_PIXEL_UNPACK_BUFFER, unpackBuffer);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 8);
	Texture substring(std::string_view(textureWithSuffix).substr(0, file.size()), false);
	std::array<unsigned char, 6> pixels{};
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glGetTextureImage(substring.getTextureID(), 0, GL_RGB, GL_UNSIGNED_BYTE, static_cast<GLsizei>(pixels.size()), pixels.data());
	glPixelStorei(GL_PACK_ALIGNMENT, 4);
	GLint unpack = 0, unpackRowLength = 0, unpackBinding = 0;
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack);
	glGetIntegerv(GL_UNPACK_ROW_LENGTH, &unpackRowLength);
	glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpackBinding);
	glDeleteBuffers(1, &unpackBuffer);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	require(pixels == std::array<unsigned char, 6>{ 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 } && unpack == 4 &&
			unpackRowLength == 8 && static_cast<GLuint>(unpackBinding) == unpackBuffer,
			"Exact path views and odd-width image rows preserve byte layout and caller unpack state");

	aiScene scene;
	scene.mNumTextures = 1;
	scene.mTextures = new aiTexture*[1]{ new aiTexture };
	auto& embedded = *scene.mTextures[0];
	for (const auto* key : { "*", "*+0", "*-1", "*0extra", "*\xff", "*4294967296", "*1" })
		require(!graphics.loadTexture(key, aiTextureType_DIFFUSE, &scene), "Invalid embedded index must fail before decode");
	require(!graphics.loadTexture("*0", aiTextureType_DIFFUSE), "Embedded references require an import scene");
	require(!graphics.loadTexture("*0", aiTextureType_DIFFUSE, &scene), "Embedded payload is required");
	embedded.pcData = new aiTexel[1]{};
	embedded.mWidth = std::numeric_limits<unsigned int>::max();
	require(!graphics.loadTexture("*0", aiTextureType_DIFFUSE, &scene), "Reject stb byte-length narrowing");
	embedded.mHeight = 1;
	require(!graphics.loadTexture("*0", aiTextureType_DIFFUSE, &scene), "Reject oversized raw dimensions");
	embedded.mHeight = 0;
	embedded.mWidth = 4;
	require(!graphics.loadTexture("*0", aiTextureType_DIFFUSE, &scene), "Corrupt compressed texture is rejected");
	delete[] embedded.pcData;
	embedded.pcData = new aiTexel[(rgb.size() + sizeof(aiTexel) - 1) / sizeof(aiTexel)];
	std::ranges::copy(rgb, reinterpret_cast<char*>(embedded.pcData));
	embedded.mWidth = static_cast<unsigned int>(rgb.size());
	const auto compressed = graphics.loadTexture("*0", aiTextureType_DIFFUSE, &scene);
	require(compressed && compressed->getHeight() == 2, "Embedded texture must retry after failed decode");
	embedded.mWidth = embedded.mHeight = 1;
	embedded.pcData[0] = { 10, 20, 30, 255 };
	const auto raw = graphics.loadTexture("*0", aiTextureType_DIFFUSE, &scene);
	std::array<unsigned char, 4> rawPixel{};
	require(raw && raw->getTextureID() != compressed->getTextureID(), "Direct loads must not reuse stale scene-address keys");
	glGetTextureImage(raw->getTextureID(), 0, GL_RGBA, GL_UNSIGNED_BYTE, static_cast<GLsizei>(rawPixel.size()), rawPixel.data());
	require(rawPixel == std::array<unsigned char, 4>{ 30, 20, 10, 255 }, "Assimp raw BGRA channels are uploaded in the expected order");
	verifyMaterialFallback(directory, image);

	driverCreateShader = glad_glCreateShader;
	glad_glCreateShader = rejectShader;
	require(!graphics.loadStartupShaders(shaders) && glad_glCreateShader == driverCreateShader &&
			glad_glGetError() == GL_NO_ERROR, "Driver-rejected shader creation must allow retry");
	require(graphics.loadStartupShaders(shaders), "Load production bake shaders");
	const auto panorama = directory / "grayscale.tga";
	const auto convert = graphics.getShader("equirectangularToCubemap");
	const auto irradiance = graphics.getShader("irradiance");
	const auto prefilter = graphics.getShader("prefilter");
	const auto brdf = graphics.getShader("brdf");
	write(panorama, "invalid HDR input");
	require(!graphics.loadEnvironmentMap("retry", panorama.string(), convert, irradiance, prefilter, brdf) &&
			!graphics.getEnvironmentMap("retry"), "Invalid panorama cannot publish an environment");
	std::string grayTga(18, '\0');
	grayTga[2] = 3; // uncompressed 8-bit grayscale TGA
	grayTga[12] = 2;
	grayTga[14] = 2;
	grayTga[16] = 8;
	grayTga += std::string("\xff\xff\xff\xff", 4);
	write(panorama, grayTga);
	const auto panoramaPath = panorama.string();
	const auto panoramaWithSuffix = panoramaPath + ".unreadable";
	glDisable(GL_CULL_FACE);
	Texture cube(std::string_view(panoramaWithSuffix).substr(0, panoramaPath.size()), convert);
	std::array<float, 3> skyPixel{};
	glGetTextureSubImage(cube.getTextureID(), 0, 256, 256, 0, 1, 1, 1, GL_RGB, GL_FLOAT,
						 static_cast<GLsizei>(sizeof(skyPixel)), skyPixel.data());
	require(std::ranges::all_of(skyPixel, [](float channel) { return nearlyEqual(channel, 1.0f); }),
			"Panorama upload expands a grayscale image to three real components");
	{
		FrameBuffer draw(3, 3, { { FrameBufferAttachmentType::Color, FrameBufferTextureFormat::RGBA8 } });
		FrameBuffer read(2, 2, { { FrameBufferAttachmentType::Color, FrameBufferTextureFormat::RGBA8 } });
		draw.bindDraw();
		read.bindRead();
		glViewport(1, 2, 3, 4);
		FramebufferProbe probe(9); // Panoramic FBO + six faces, then irradiance FBO + its first attachment.
		require(!graphics.loadEnvironmentMap("retry", panoramaPath, convert, irradiance, prefilter, brdf) &&
				!graphics.getEnvironmentMap("retry"), "Late bake failure must prevent cache publication");
		probe.verifyCleanup(2, 4);
		std::array<GLint, 4> viewport{};
		GLint drawBinding = 0, readBinding = 0;
		glGetIntegerv(GL_VIEWPORT, viewport.data());
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawBinding);
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readBinding);
		require(viewport == std::array<GLint, 4>{ 1, 2, 3, 4 } &&
				static_cast<GLuint>(drawBinding) == draw.getRendererID() && static_cast<GLuint>(readBinding) == read.getRendererID(),
				"A failed bake restores the caller's viewport and split framebuffer bindings");
	}
	FrameBuffer::unbind();
	const auto hdr = directory / "retry.hdr";
	for (const auto& pair : imagePairs(shaders.parent_path().parent_path()))
	{
		const auto path = (directory / ("retry." + pair.name)).string();
		write(path, pair.shortInput);
		require(!graphics.loadTexture(path, aiTextureType_DIFFUSE) && !graphics.getTexture(path),
				"Truncated disk image published for " + pair.name);
		aiScene imported;
		imported.mNumTextures = 1;
		imported.mTextures = new aiTexture*[1]{ new aiTexture };
		auto& payload = *imported.mTextures[0];
		payload.pcData = new aiTexel[(pair.complete.size() + sizeof(aiTexel) - 1) / sizeof(aiTexel)];
		std::ranges::copy(pair.complete, reinterpret_cast<char*>(payload.pcData));
		payload.mWidth = static_cast<unsigned int>(pair.shortInput.size());
		require(!graphics.loadTexture("*0", aiTextureType_DIFFUSE, &imported), "Short embedded image published for " + pair.name);
		require(!graphics.loadEnvironmentMap("hdr-retry", path, convert, irradiance, prefilter, brdf) &&
				!graphics.getEnvironmentMap("hdr-retry"), "Short panorama published for " + pair.name);

		write(path, pair.complete);
		payload.mWidth = static_cast<unsigned int>(pair.complete.size());
		const auto disk = graphics.loadTexture(path, aiTextureType_DIFFUSE);
		const auto repaired = graphics.loadTexture("*0", aiTextureType_DIFFUSE, &imported);
		require(disk && repaired && graphics.getTexture(path) == disk, "Image retry failed for " + pair.name);
		const auto sample = [](const Texture& texture) {
			std::array<unsigned char, 4> pixel{};
			glGetTextureSubImage(texture.getTextureID(), 0, 0, 0, 0, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, sizeof(pixel), pixel.data());
			return pixel;
		};
		const auto pixel = sample(*disk);
		require(pixel == sample(*repaired), "Embedded and disk retry pixel mismatch for " + pair.name);
		if (pair.name == "bmp" || pair.name.ends_with("tga"))
			require(pixel == std::array<unsigned char, 4>{ 0, 255, 0, 255 }, "Repaired row orientation for " + pair.name);
		if (pair.name == "jpeg")
			require(pixel[0] == 188, "Helmet albedo retry must recover its original first red channel");
		std::cout << "Rejected disk, embedded and panorama, repaired pixels PASS " << pair.name << '\n';
	}
	for (const auto& rejected : unsupportedImages())
	{
		const auto path = (directory / ("unsupported-" + rejected.name + ".img")).string();
		write(path, rejected.bytes);
		require(!graphics.loadTexture(path, aiTextureType_DIFFUSE) && !graphics.getTexture(path),
				"Unsupported disk image published for " + rejected.name);
		aiScene imported;
		imported.mNumTextures = 1;
		imported.mTextures = new aiTexture*[1]{ new aiTexture };
		auto& payload = *imported.mTextures[0];
		payload.pcData = new aiTexel[(rejected.bytes.size() + sizeof(aiTexel) - 1) / sizeof(aiTexel)];
		std::ranges::copy(rejected.bytes, reinterpret_cast<char*>(payload.pcData));
		payload.mWidth = static_cast<unsigned int>(rejected.bytes.size());
		require(!graphics.loadTexture("*0", aiTextureType_DIFFUSE, &imported),
				"Unsupported embedded image published for " + rejected.name);
		require(!graphics.loadEnvironmentMap("unsupported-retry", path, convert, irradiance, prefilter, brdf) &&
				!graphics.getEnvironmentMap("unsupported-retry"),
				"Unsupported panorama published for " + rejected.name);
		require(glad_glGetError() == GL_NO_ERROR, "Unsupported image rejection leaked GL error for " + rejected.name);

		if (rejected.name == "psd-16-rle-truncated")
		{
			// Replacing an unsupported file at the same path with a supported red TGA must recover cleanly.
			std::string redTga(18, '\0');
			redTga[2] = 2;
			redTga[12] = 4;
			redTga[14] = 2;
			redTga[16] = 24;
			for (int i = 0; i < 8; ++i)
				redTga += std::string("\x00\x00\xff", 3);
			write(path, redTga);
			aiScene repairedScene;
			repairedScene.mNumTextures = 1;
			repairedScene.mTextures = new aiTexture*[1]{ new aiTexture };
			auto& repairedPayload = *repairedScene.mTextures[0];
			repairedPayload.pcData = new aiTexel[(redTga.size() + sizeof(aiTexel) - 1) / sizeof(aiTexel)];
			std::ranges::copy(redTga, reinterpret_cast<char*>(repairedPayload.pcData));
			repairedPayload.mWidth = static_cast<unsigned int>(redTga.size());
			const auto disk = graphics.loadTexture(path, aiTextureType_DIFFUSE);
			const auto embedded = graphics.loadTexture("*0", aiTextureType_DIFFUSE, &repairedScene);
			require(disk && embedded && graphics.getTexture(path) == disk, "Recovery after unsupported PSD rejection failed");
			const auto sample = [](const Texture& texture) {
				std::array<unsigned char, 4> pixel{};
				glGetTextureSubImage(texture.getTextureID(), 0, 0, 0, 0, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, sizeof(pixel), pixel.data());
				return pixel;
			};
			require(sample(*disk) == std::array<unsigned char, 4>{ 255, 0, 0, 255 } &&
					sample(*embedded) == std::array<unsigned char, 4>{ 255, 0, 0, 255 },
					"Recovered red TGA after rejected PSD must upload exact red pixels");
		}
		std::cout << "Rejected unsupported disk, embedded and panorama PASS " << rejected.name << '\n';
	}
	const std::string flatHeader = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 4\n";
	{
		std::string bright = flatHeader;
		for (int pixel = 0; pixel < 8; ++pixel)
			bright += "\x93\x40\x20\x91"; // RGB 75264, 32768, 16384
		write(hdr, bright);
		Texture highlight(hdr.string(), convert);
		glGetTextureSubImage(highlight.getTextureID(), 0, 256, 256, 0, 1, 1, 1, GL_RGB, GL_FLOAT,
							 static_cast<GLsizei>(sizeof(skyPixel)), skyPixel.data());
		require(skyPixel == std::array<float, 3>{ 65504.0f, 32768.0f, 16384.0f },
				"Bright HDR highlights must stay finite without dimming in-range channels");
	}
	const std::string rgbe = "\x80\x40\x20\x81";
	const std::string flat = flatHeader + rgbe + rgbe + rgbe + rgbe + rgbe + rgbe + rgbe + rgbe;
	const std::string rle = "#?RGBE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 8\n" +
		std::string("\x02\x02\x00\x08\x88\x80\x88\x40\x88\x20\x08\x81\x81\x81\x81\x81\x81\x81\x81", 19);
	const auto bake = [&](std::string_view name, std::string* reason = nullptr) {
		return graphics.loadEnvironmentMap(std::string(name), hdr.string(), convert, irradiance, prefilter, brdf, reason);
	};
	std::string ambiguousHeader = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n";
	ambiguousHeader.push_back('\0');
	ambiguousHeader += "\n-Y 2 +X 4\n\n-Y 1 +X 1\n" + rgbe;
	write(hdr, ambiguousHeader);
	std::string hdrReason;
	require(!bake("hdr-retry", &hdrReason) && !graphics.getEnvironmentMap("hdr-retry") &&
			hdrReason.find("HDR header contains an embedded NUL") != std::string::npos,
			"HDR validation and the decoder must use the same resolution and pixel offset");
	for (const auto* complete : { &flat, &rle })
	{
		write(hdr, std::string_view(*complete).substr(0, complete->size() - 1));
		std::string reason;
		require(!bake("hdr-retry", &reason) && !graphics.getEnvironmentMap("hdr-retry") &&
				reason.find("Truncated HDR pixel data") != std::string::npos, "Flat and RLE truncation must fail before baking");
		write(hdr, *complete);
		Texture repaired(hdr.string(), convert);
		glGetTextureSubImage(repaired.getTextureID(), 0, 256, 256, 0, 1, 1, 1, GL_RGB, GL_FLOAT,
							 static_cast<GLsizei>(sizeof(skyPixel)), skyPixel.data());
		require(nearlyEqual(skyPixel[0], 1.0f) && nearlyEqual(skyPixel[1], 0.5f) && nearlyEqual(skyPixel[2], 0.25f),
				"Complete flat and RLE inputs produce the expected panorama pixels");
	}

	{
		FramebufferProbe cleanup(0);
		driverUniform = glad_glUniform1f;
		glad_glUniform1f = rejectRoughness;
		std::string reason;
		require(!bake("hdr-retry", &reason) && !graphics.getEnvironmentMap("hdr-retry") &&
				reason.find("Prefilter bake setup failed") != std::string::npos && glad_glUniform1f == driverUniform,
				"A rejected roughness upload must stop the bake before publication");
		cleanup.verifyCleanup(3, 5);
		std::cout << "Rejected: " << reason << '\n';
	}
	for (const auto& [draw, stage] : std::array<std::pair<int, const char*>, 4>{ {
		{ 1, "Panorama conversion" }, { 7, "Irradiance bake" }, { 13, "Prefilter bake" }, { 43, "BRDF bake" }
	} })
	{
		DriverRejection rejected(0, draw);
		FramebufferProbe cleanup(0);
		std::string reason;
		require(!bake("hdr-retry", &reason) && !graphics.getEnvironmentMap("hdr-retry") &&
				reason.find(stage) != std::string::npos, "Every required bake stage must reject failed draw submissions with its stage name");
		std::cout << "Rejected: " << reason << '\n';
		rejected.verifyDrawRejected();
		cleanup.verifyCleanup(1, 2);
	}
	const auto environment = bake("hdr-retry");
	require(environment && environment->isLoaded(), "A repaired environment can reuse the rejected key");
	environment->bindBRDFLUT(15);
	GLint lut = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &lut);
	std::array<float, 2> brdfPixel{};
	glGetTextureSubImage(lut, 0, 256, 256, 0, 1, 1, 1, GL_RG, GL_FLOAT, sizeof(brdfPixel), brdfPixel.data());
	require(brdfPixel[0] > 0.5f && brdfPixel[0] < 1.0f, "Repaired BRDF bake returns a valid center LUT pixel");
	std::cout << "Repaired BRDF center red: " << brdfPixel[0] << '\n';
	const auto alternate = directory / "alternate.hdr";
	glEnable(GL_CULL_FACE);
	require(graphics.selectEnvironment(hdr, hdrReason), "Select initial runtime environment");
	const auto first = graphics.getEnvironmentMap("default");
	first->intensity = 0.125f;
	write(alternate, "invalid HDR");
	require(!graphics.selectEnvironment(alternate, hdrReason) && !hdrReason.empty() &&
			graphics.getEnvironmentMap("default") == first && graphics.activeEnvironmentPath() == hdr &&
			glIsEnabled(GL_CULL_FACE), "Failed selection must preserve lighting, selection and culling");
	write(alternate, flat);
	require(graphics.selectEnvironment(alternate, hdrReason) && hdrReason.empty() &&
			graphics.getEnvironmentMap("default") != first && graphics.activeEnvironmentPath() == alternate &&
			glIsEnabled(GL_CULL_FACE), "Repaired environment must replace active lighting and restore culling");
	require(graphics.getEnvironmentMap("default")->intensity == 1.0f, "New environments start at full intensity");
	require(graphics.selectEnvironment(hdr, hdrReason) && graphics.getEnvironmentMap("default") == first,
			"Returning to an environment must reuse its baked textures");
	require(graphics.getEnvironmentMap("default")->intensity == 0.125f, "Switching back restores IBL intensity");
	glDisable(GL_CULL_FACE);
	require(glGetError() == GL_NO_ERROR, "Resource admission and failed bake must leave no GL error");
	std::cout << "Admission fixtures PASS\n";
}
