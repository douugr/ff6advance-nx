# Nintendo Switch (devkitA64 + libnx) target wiring. Configure through
# switch/build.sh. The Switch host is the shared desktop host with SDL2 from
# the devkitPro portlibs, presenting through SDL_Renderer (GLES2 on Mesa).
option(FF6_SWITCH_LAUNCHER "Include the Dear ImGui settings screen" ON)
option(FF6_SWITCH_LTO "Link-time optimization across the runtime (not the generated banks)" ON)

function(ff6_switch_target target)
    target_sources(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/switch/switch_main.c
        ${CMAKE_CURRENT_SOURCE_DIR}/switch/fs_switch.c)
    # Horizon cannot rename over a file: see fs_switch.c.
    target_link_options(${target} PRIVATE -Wl,--wrap=rename,--wrap=link)
    # newlib has no SSIZE_MAX (recomp-persistence-core/src/atomic_file.c).
    target_compile_definitions(recomp_persistence_core PRIVATE SSIZE_MAX=__PTRDIFF_MAX__)
    # stb arrives with the desktop OpenGL presenter, which is not built here.
    set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/src/qol_bezel.c
        ${CMAKE_CURRENT_SOURCE_DIR}/src/qol_panels.c
        APPEND PROPERTY INCLUDE_DIRECTORIES ${SNESRECOMP_ROOT}/third_party)
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/switch/compat)
    if(FF6_SWITCH_LAUNCHER)
        recomp_target_launcher_ui(${target} CONSOLE snes)
        target_compile_definitions(${target} PRIVATE FF6_SWITCH_LAUNCHER=1
            IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
        set_source_files_properties(${RECOMP_UI_ROOT}/src/third_party/tinyfiledialogs.c
            PROPERTIES HEADER_FILE_ONLY ON)
        target_sources(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/switch/tinyfd_switch.c)
    else()
        target_include_directories(${target} PRIVATE ${RECOMP_UI_ROOT}/src)
    endif()
    target_link_libraries(${target} PRIVATE nx m)

    # The interpreter, bus, PPU and APU call each other across files for every
    # guest cycle, so inlining across them matters. The generated banks (300 MB
    # of C) stay out: LTO over them would need far more memory than it returns.
    get_target_property(_srcs ${target} SOURCES)
    set(_gen "")
    foreach(_s IN LISTS _srcs)
        if(_s MATCHES "/src/gen/")
            list(APPEND _gen "${_s}")
        elseif(FF6_SWITCH_LTO AND _s MATCHES "/runner/src/.*\\.c$")
            set_property(SOURCE "${_s}" APPEND PROPERTY COMPILE_OPTIONS -flto)
        endif()
    endforeach()
    if(_gen)
        set_property(SOURCE ${_gen} APPEND PROPERTY COMPILE_OPTIONS -O2)
    endif()
    if(FF6_SWITCH_LTO)
        target_link_options(${target} PRIVATE -flto=4 -O3)
    endif()

    set_target_properties(${target} PROPERTIES OUTPUT_NAME FF6Advance SUFFIX .elf)
    nx_generate_nacp(${target}.nacp NAME "Final Fantasy VI SNES Advance"
        AUTHOR "static recompilation" VERSION "${GAME_RELEASE_VERSION}")
    set(_icon "${CMAKE_CURRENT_SOURCE_DIR}/switch/icon.jpg")
    if(EXISTS "${_icon}")
        nx_create_nro(${target} OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/FF6Advance.nro
            NACP ${target}.nacp ICON "${_icon}")
    else()
        nx_create_nro(${target} OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/FF6Advance.nro
            NACP ${target}.nacp)
    endif()
endfunction()
