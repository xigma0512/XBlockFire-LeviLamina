add_rules("mode.debug", "mode.release")

add_repositories("levimc-repo https://github.com/LiteLDev/xmake-repo.git")

option("target_type")
    set_default("server")
    set_showmenu(true)
    set_values("server", "client")
option_end()

add_requires("levilamina 26.60.14", {configs = {target_type = get_config("target_type")}})
add_requires("levibuildscript")

if not has_config("vs_runtime") then
    set_runtimes("MD")
end

target("xblockfire")
    add_rules("@levibuildscript/linkrule")
    add_rules("@levibuildscript/modpacker", {modName = "xblockfire", modVersion = "1.0.5"})
    if is_plat("windows") then
        add_defines("NOMINMAX", "UNICODE", "_HAS_CXX23=1")
        set_exceptions("none")
        add_cxflags("/EHa", "/utf-8", "/W4", "/w44265", "/w44289", "/w44296", "/w45263", "/w44738", "/w45204")
        add_cxflags(
            "/EHs",
            "-Wno-microsoft-cast",
            "-Wno-invalid-offsetof",
            "-Wno-c++2b-extensions",
            "-Wno-microsoft-include",
            "-Wno-overloaded-virtual",
            "-Wno-ignored-qualifiers",
            "-Wno-missing-field-initializers",
            "-Wno-potentially-evaluated-expression",
            "-Wno-pragma-system-header-outside-header",
            {tools = {"clang_cl"}}
        )
        set_toolchains("clang-cl")
    end
    add_packages("levilamina")
    add_syslinks("winmm") -- timeBeginPeriod (PreciseClock.cpp)
    set_kind("shared")
    set_languages("c++20")
    set_symbols("debug")
    add_headerfiles("src/**.h")
    add_files("src/**.cpp")
    add_includedirs("src")

-- The game logic outside the server: `xmake build tests`, `xmake test`. See docs/DEVELOPMENT.md.
target("tests")
    set_kind("binary")
    set_default(false)
    set_languages("c++20")
    if is_plat("windows") then
        add_defines("NOMINMAX", "UNICODE", "_HAS_CXX23=1")
        set_exceptions("none")
        add_cxflags("/EHa", "/EHs", "/utf-8", "-w") -- the warnings of src/ come with the plugin
        set_toolchains("clang-cl")
    end
    -- only the headers: LeviLamina.dll exists inside the server only
    add_packages("levilamina", {links = "fmt"})
    add_includedirs("tests/fake", "src") -- in this order: tests/fake/xbf/api/ConfigFile.h
    add_files("tests/**.cpp")
    -- the real game/, without what is nothing but engine and client: tests/fake/GameStubs.cpp
    add_files("src/xbf/api/Scheduler.cpp", "src/xbf/api/WorkTimer.cpp", "src/xbf/api/HitchLog.cpp",
              "src/xbf/game/*.cpp", "src/xbf/game/ui/hud/**.cpp",
              "src/xbf/game/ui/form/results/ResultsTable.cpp", "src/xbf/game/ui/form/lobby/*.cpp",
              "src/xbf/game/ui/form/admin/*.cpp", "src/xbf/game/ui/form/rooms/*.cpp", "src/xbf/game/command/handlers/*.cpp")
    for _, folder in ipairs({"combat", "core", "event", "media", "player", "settings", "util", "world"}) do
        add_files("src/xbf/game/" .. folder .. "/**.cpp")
    end
    add_tests("default", {realtime_output = true})
