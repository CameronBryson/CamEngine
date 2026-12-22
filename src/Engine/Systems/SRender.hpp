#pragma once
#include "Engine/Components.hpp"
#include "glm/fwd.hpp"
#include <EnvironmentMap.hpp>
#include <platform.hpp>
#include <UniformBuffer.hpp>
#include "UniformStructs.hpp"
#include <FrameBuffer.hpp>
#include <FrameCapture.hpp>
#include <Texture.hpp>
#include "Mesh.hpp"
#include <string>
struct ImGuiContext;
class BaseScene;
class Shader;
struct RenderItem
{
	std::shared_ptr<Mesh> mesh;
	glm::mat4 transform;
	glm::mat4 previousTransform;
	float distance;
};
struct SceneBounds
{
	glm::vec3 center;
	float radius;
	glm::vec3 min;
	glm::vec3 max;
};
class SRender
{
public:
	explicit SRender(BaseScene* scene);

	// Core system functions
	void init();
	void lateInit();
	static void beginFrame();
	void render(float dt);

private:
	// Initialization helpers
	void initImGui();
	struct ImGuiContextDeleter
	{
		void operator()(ImGuiContext* context) const;
	};
	// GPU members are destroyed first. The filename stays alive through ImGui shutdown.
	std::string mImGuiIniFilename;
	std::unique_ptr<ImGuiContext, ImGuiContextDeleter> mImGuiContext;
	void initFramebuffers();
	void calculateSceneBounds();

	// Light data building
	void buildLightData(LightData& lightData) const;
	void buildDirectionalLights(LightData& lightData) const;
	void buildPointLights(LightData& lightData) const;
	void buildSpotLights(LightData& lightData) const;

	// Render passes
	void updateCameraUniforms() const;
	void buildRenderLists();
	void shadowPass(const LightData& lightData) const;
	void geometryPass() const;
	void ssaoPass();
	void lightingPass();
	void forwardPass();
	void postProcessPass(float dt);


	void renderDirectionalShadows(const LightData& lightData) const;
	void renderSpotShadows(const LightData& lightData) const;
	void renderPointShadows(const LightData& lightData) const;

	// Post-processing
	void bloomPass() const;
	void hdrPass() const;
	void taaPass();
	void fxaaPass();
	void ssrPass() const;
	void bindSkyboxResources(const std::shared_ptr<Shader>& shader) const;
	void unbindSkyboxResources() const;
	void bindShadowMaps(const std::shared_ptr<Shader>& shader) const;

	// Drawing helpers
	static void drawRenderList(const std::vector<RenderItem>& renderList, std::shared_ptr<Shader>& shader, bool bindMaterial = false);
	void drawImGui();
	void drawEnvironmentSelector();
	std::vector<std::string> mEnvironmentFiles;
	std::string mEnvironmentError;

	void generateSSAOKernel();
	void generateSSAONoise();
	void generateHaltonSequence();

	// Scene data
	BaseScene* mScene;
	mutable FrameCapture mCapture;
	SceneBounds mSceneBounds;

	// Uniform buffers
	std::shared_ptr<UniformBuffer> mCameraUBO;
	std::shared_ptr<UniformBuffer> mLightUBO;

	// Framebuffers
	std::shared_ptr<FrameBuffer> mGBuffer;
	std::shared_ptr<FrameBuffer> mDirectionalShadowMapBuffer;
	std::shared_ptr<FrameBuffer> mSpotShadowMapBuffer;
	std::shared_ptr<FrameBuffer> mPointShadwMapBuffer;
	std::shared_ptr<FrameBuffer> mHDRFrameBuffer;
	std::shared_ptr<FrameBuffer> mBloomFrameBuffer;
	std::shared_ptr<FrameBuffer> mPingPongFBO[2];
	std::shared_ptr<FrameBuffer> mFXAAFrameBuffer;
	std::shared_ptr<FrameBuffer> mTAACurrentFrameBuffer;
	std::shared_ptr<FrameBuffer> mTAAPreviousFrameBuffer;
	std::shared_ptr<FrameBuffer> mSSRBuffer;




	// Shadow mapping settings
	const int mShadowMapWidth = 512;
	const int mShadowMapHeight = 512;
	bool mEnableShadows = true;
	float nearPlane = 1.0f;
	float farPlane = 25.0f;

	// Post-processing settings
	float mExposure = 1.0f;
	bool mHDR = true;
	bool mACES = true;
	float mContrast = 1.0f;
	float mSaturation = 1.0f;
	float mBrightness = 0.0f;
	bool bloomEnabled = true;
	bool ssaoEnabled = true;
	float bloomThreshold = 1.0f;
	float bloomStrength = 0.6f;
	int bloomBlurPasses = 3;
	float mBloomScatteringCoefficient = 1.0f;
	int mBloomKernelSize = 15;
	float mBloomSoftThreshold = 0.4f;
	bool mFXAAEnabled = true;
	float mFXAAEdgeThreshholdMin = 0.1f;
	float mFXAAEdgeThreshholdMax = 0.2f;
	float mFXAASubPixelQuality = 0.75f;
	bool mTAAEnabled = true;
	bool mShowEdges = false;
	float mTAABlendFactor = 0.7f;
	float mEdgeBlendThreshold = 0.1f;
	float mMinBlendAtEdges = 0.6;
	float mEdgeResponsive = 3.0f;
	static constexpr int HALTON_SAMPLES = 16;
	std::vector<glm::vec2> mHaltonPattern;
	int mJitterIndex = 0;
	glm::vec2 mCurrentJitter{ 0.0f };
	glm::vec2 mPreviousJitter{ 0.0f };
	float mJitterScale = 0.2f;
	bool mFirstFrame = true;


	// SSAO data
	std::shared_ptr<FrameBuffer> mSSAOBuffer;
	std::shared_ptr<FrameBuffer> mSSAOBlurBuffer;
	std::vector<glm::vec3> mSSAOKernel;
	std::shared_ptr<Texture> mSSAONoise;

	// SSAO settings
	static constexpr int SSAO_KERNEL_SIZE = 16;
	static constexpr int SSAO_NOISE_SIZE = 4;
	float mSSAORadius = 0.5f;
	float mSSAOBias = 0.025f;
	float mSSAOPower = 0.8f;
	float mSSAOMinDistance = 0.01f;
	float mSSAOMaxDistance = 0.5f;

	float mSSAOBlurRadius = 2.0f;
	float mSSAOBlurDepthThreshold = 0.1f;
	float mSSAOBlurNormalThreshold = 0.1f;


	//Frustum culling
	int mCulledMeshes = 0;
	std::vector<RenderItem> mOpaqueRenderList;
	std::vector<RenderItem> mTransparentRenderList;

	//SSR
	bool mSSREnabled = true;
	float mSSRReflectionIntensity = 1.2f;
	float mSSRRayThickness = 0.05f;
	int mSSRMaxRaySteps = 96;
	float mSSRMinReflectivity = 0.0f;
	float mSSRReflectionFalloffDistance = 500.0f;
	float mSSRRayOffset = 1.0f;
};
