#pragma once

#include <string_view>

struct StartupShader
{
	std::string_view name;
	std::string_view vertex;
	std::string_view fragment;
	std::string_view geometry{};
};

inline constexpr StartupShader STARTUP_SHADERS[] = {
	{ "Skybox", "Shaders/skybox.vert", "Shaders/skybox.frag" },
	{ "ShadowMap", "Shaders/shadowmap.vert", "Shaders/shadowmap.frag" },
	{ "PointShadowMap", "Shaders/pointshadow.vert", "Shaders/pointshadow.frag", "Shaders/pointshadow.geom" },
	{ "HDR", "Shaders/hdr.vert", "Shaders/hdr.frag" },
	{ "BloomBlur", "Shaders/bloomblur.vert", "Shaders/bloomblur.frag" },
	{ "GBuffer", "Shaders/gbuffer.vert", "Shaders/gbuffer.frag" },
	{ "Deferred", "Shaders/deferred.vert", "Shaders/deferred.frag" },
	{ "SSAO", "Shaders/ssao.vert", "Shaders/ssao.frag" },
	{ "SSAOBlur", "Shaders/ssaoblur.vert", "Shaders/ssaoblur.frag" },
	{ "FXAA", "Shaders/fxaa.vert", "Shaders/fxaa.frag" },
	{ "TAA", "Shaders/taa.vert", "Shaders/taa.frag" },
	{ "BloomExtract", "Shaders/bloomextract.vert", "Shaders/bloomextract.frag" },
	{ "SSR", "Shaders/ssr.vert", "Shaders/ssr.frag" },
	{ "Forward", "Shaders/forward.vert", "Shaders/forward.frag" },
	{ "equirectangularToCubemap", "Shaders/cubemap.vert", "Shaders/equirect_to_cubemap.frag" },
	{ "irradiance", "Shaders/cubemap.vert", "Shaders/irradiance.frag" },
	{ "prefilter", "Shaders/cubemap.vert", "Shaders/prefilter.frag" },
	{ "brdf", "Shaders/brdf.vert", "Shaders/brdf.frag" },
};
