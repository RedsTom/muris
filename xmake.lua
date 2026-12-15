add_rules("mode.debug", "mode.release")
add_rules("plugin.compile_commands.autoupdate", {outputdir = ".", lsp = "clangd"})
-- Use standard /I instead of MSVC /external:I so clangd (Zed / VS Code) resolves xmake package headers.
set_policy("package.include_external_headers", false)

set_project("controlscreen")
set_languages("c11", "cxx17")

option("lang")
    set_default("fr")
    set_showmenu(true)
    set_values("fr", "en")
    set_description("UI language compiled into binary (fr or en)")
option_end()

-- Custom xmake package for LVGL 9.2.2: compiles C sources directly with MSVC/Clang/GCC
-- (avoids upstream CMakeLists.txt ARM .S assembly and dllimport issues on Windows).
package("lvgl")
    set_homepage("https://lvgl.io")
    set_description("Light and Versatile Graphics Library (v9)")
    set_license("MIT")

    add_urls("https://github.com/lvgl/lvgl.git")
    add_versions("9.2.2", "v9.2.2")

    add_configs("lv_conf_dir", {description = "Directory containing lv_conf.h", default = "", type = "string"})

    on_install(function (package)
        local conf_dir = (package:config("lv_conf_dir") or ""):gsub("\\", "/")
        local inc_line = (#conf_dir > 0) and format('add_includedirs(".", "%s")', conf_dir) or 'add_includedirs(".")'
        io.writefile("xmake.lua", format([[
            add_rules("mode.debug", "mode.release")
            target("lvgl")
                set_kind("static")
                set_languages("c11")
                add_files("src/**.c")
                %s
                add_defines("LV_CONF_INCLUDE_SIMPLE", "LV_LVGL_H_INCLUDE_SIMPLE", "LV_ATTRIBUTE_EXTERN_DATA=", "SDL_MAIN_HANDLED")
        ]], inc_line))
        import("package.tools.xmake").install(package)
        os.cp("*.h", package:installdir("include"))
        os.cp("src", package:installdir("include"))
    end)
package_end()

add_requires("lvgl 9.2.2", {configs = {lv_conf_dir = path.join(os.projectdir(), "sim")}})
add_requires("libsdl2")
add_requires("cjson")
add_requires("ixwebsocket", {configs = {use_tls = true, ssl = "mbedtls"}})

target("controlscreen_sim")
    set_kind("binary")
    set_default(true)

    add_files(
        "src/app/*.cpp",
        "src/ui/*.cpp",
        "src/ui/assets/*.c",
        "sim/*.cpp"
    )
    add_includedirs("src", "sim")
    add_defines("LV_CONF_INCLUDE_SIMPLE", "LV_LVGL_H_INCLUDE_SIMPLE", "LV_ATTRIBUTE_EXTERN_DATA=", "SDL_MAIN_HANDLED")
    add_options("lang")
    if get_config("lang") == "en" then
        add_defines("MURIS_LANG_EN")
    else
        add_defines("MURIS_LANG_FR")
    end
    add_packages("lvgl", "libsdl2", "cjson", "ixwebsocket")

    if is_plat("windows") then
        add_cxflags("/utf-8")
        add_syslinks("ws2_32", "user32", "gdi32", "winmm", "imm32", "ole32", "oleaut32", "version", "uuid", "advapi32", "setupapi", "shell32")
    end

    set_rundir("$(projectdir)")
target_end()

-- Portable unit tests for src/app (no LVGL, no OS-specific transport).
target("controlscreen_tests")
    set_kind("binary")
    set_default(false)

    add_files(
        "tests/*.cpp",
        "src/app/*.cpp"
    )
    add_includedirs("src", "tests")
    add_options("lang")
    if get_config("lang") == "en" then
        add_defines("MURIS_LANG_EN")
    else
        add_defines("MURIS_LANG_FR")
    end
    add_packages("cjson")

    if is_plat("windows") then
        add_cxflags("/utf-8")
    end
    set_rundir("$(projectdir)")
target_end()
