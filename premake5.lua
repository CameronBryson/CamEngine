include "dependencies/conandeps.premake5.lua"

newoption {
    trigger = "verification",
    value = "MODE",
    description = "Generate an isolated build with verification fixtures",
    allowed = {
        { "baseline", "Normal compiler settings" },
        { "trace", "Compile with all spdlog calls enabled" }
    }
}

local verification = _OPTIONS["verification"]
local output = verification and ("build/verification/" .. verification) or "build"

workspace "CamEngine"
    configurations { "Debug", "Release" }
    architecture "x64"
    if verification then
        location(output)
    end

    local function configureEngineBuild()
        kind "ConsoleApp"
        language "C++"
        cppdialect "C++latest"

        targetdir(output .. "/%{cfg.buildcfg}/bin")
        objdir(output .. "/%{cfg.buildcfg}/obj")

        pchheader "pch.hpp"
        pchsource "src/pch.cpp"
        includedirs {
            "src",
            "src/**"
        }
        
        files {
            "src/**.h",
            "src/**.hpp",
            "src/**.cpp"
        }

        flags {
            "MultiProcessorCompile",  
            "NoMinimalRebuild"        
        }

        warnings "Extra"                   
        vectorextensions "AVX2"           
        defines {
            "_CRT_SECURE_NO_WARNINGS",     
            "NOMINMAX",
            "WIN32_LEAN_AND_MEAN"
        }

        filter "configurations:Debug"
            defines { "DEBUG" }
            symbols "On"
            runtime "Debug"
            optimize "Off"
            editandcontinue "On"

        filter "configurations:Release"
            defines { "NDEBUG" }
            optimize "Speed"
            runtime "Release"
            flags { "LinkTimeOptimization" }
            inlining "Auto"

        filter {}

        conan_setup()
        linkoptions { "/IGNORE:4099" }

        if verification == "trace" then
            defines { "SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_TRACE" }
        end
    end

    project "CamEngine"
        location(verification and output or "src")
        configureEngineBuild()

    if verification then
        project "CamEngineVerification"
            location(output)
            configureEngineBuild()
            defines { "CAMENGINE_STARTUP_VERIFICATION" }
            removefiles { "src/main.cpp" }
            files { "tests/**.cpp" }
            filter "files:tests/STransformHeader.cpp"
                flags { "NoPCH" }
            filter {}
    end
