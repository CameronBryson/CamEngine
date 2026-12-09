#pragma once

#include <string_view>

struct StartupShader
{
	std::string_view name;
	std::string_view vertex;
	std::string_view fragment;
	std::string_view geometry{};
	bool reloadable = true;
};

inline constexpr StartupShader STARTUP_SHADERS[] = {
	{ "Skybox", "skybox.vert", "skybox.frag" },
	{ "ShadowMap", "shadowmap.vert", "shadowmap.frag" },
	{ "PointShadowMap", "pointshadow.vert", "pointshadow.frag", "pointshadow.geom" },
	{ "HDR", "hdr.vert", "hdr.frag" },
	{ "BloomBlur", "bloomblur.vert", "bloomblur.frag" },
	{ "GBuffer", "gbuffer.vert", "gbuffer.frag" },
	{ "Deferred", "deferred.vert", "deferred.frag" },
	{ "SSAO", "ssao.vert", "ssao.frag" },
	{ "SSAOBlur", "ssaoblur.vert", "ssaoblur.frag" },
	{ "FXAA", "fxaa.vert", "fxaa.frag" },
	{ "TAA", "taa.vert", "taa.frag" },
	{ "BloomExtract", "bloomextract.vert", "bloomextract.frag" },
	{ "SSR", "ssr.vert", "ssr.frag" },
	{ "Forward", "forward.vert", "forward.frag" },
	// These programs produce the environment textures during startup.
	{ "equirectangularToCubemap", "cubemap.vert", "equirect_to_cubemap.frag", {}, false },
	{ "irradiance", "cubemap.vert", "irradiance.frag", {}, false },
	{ "prefilter", "cubemap.vert", "prefilter.frag", {}, false },
	{ "brdf", "brdf.vert", "brdf.frag", {}, false },
};
