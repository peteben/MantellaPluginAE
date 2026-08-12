-- include subprojects
includes("lib/commonlibf4")

-- set project constants
set_project("MantellaPlugin")
set_version("0.0.0")
set_license("GPL-3.0")
set_languages("c++23")
set_warnings("allextra")
set_runtimes("MT")

-- add common rules
add_rules("mode.debug", "mode.releasedbg")
add_rules("plugin.vsxmake.autoupdate")

-- "vspkg::nowide",
--[[add_requires("vcpkg::args", "vcpkg::boost-nowide", "vcpkg::boost-stacktrace",
                "vcpkg::boost-stl-interfaces", "vcpkg::fmt", "vcpkg::frozen", 
                "vcpkg::rapidcsv", "vcpkg::rsm-binary-io","vcpkg::srell", "vcpkg::rsm-mmio",
                "vcpkg::xbyak","vcpkg::cpr 1.10.5", {alias = "cpr"}, "vcpkg::nlohmann-json 3.11.3", {alias= "json"})
]]

add_requires("cpr", { alias = "cpr", system = false } ,"libcurl", { system = false })
add_requires("vcpkg::nlohmann-json 3.11.3", { alias = "json" })

-- define targets
target("MantellaPlugin")
    add_rules("commonlibf4.plugin", {
        name = "MantellaPlugin",
        author = "peteben",
        description = "F4SE plugin for Mantella",
    })
    add_packages("cpr", { public = true }, "json", { public = true }, "libcurl", { public = true }, "zlib", { public = true })

    -- add src files
    add_files("src/**.cpp")
    add_headerfiles("src/**.h")
    add_includedirs("src")
    add_includedirs("include")
    set_pcxxheader("src/pch.h")
    add_defines("_F4AE")

    -- detourxs length-disassembler engine
    add_linkdirs("src/detourxs")
    add_links("LDE64x64")
