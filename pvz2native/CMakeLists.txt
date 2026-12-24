cmake_minimum_required (VERSION 3.1)

project(pvz2native-core)

file(GLOB_RECURSE SOURCE_FILES CONFIGURE_DEPENDS src/*.c src/*.cpp)

# stb_vorbis is gone with src/audio/sound_repository.c, its only consumer. That
# file, src/audio/sles.c and src/audio/audio_engine.c were an older OpenSL
# implementation with no callers left: the live audio path is the guest-vtable
# bridge in src/dependencies/libopensles.cpp plus src/audio/audio_output.cpp.
add_executable(pvz2native ${SOURCE_FILES})
target_include_directories(pvz2native PUBLIC include/)
# M0.8.56: mcl headers needed by dynarmic/frontend/A32/a32_ir_emitter.h (trace hooks).
target_include_directories(pvz2native PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../dynarmic/externals/mcl/include ${CMAKE_CURRENT_SOURCE_DIR}/../dynarmic/externals/fmt/include ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/boost_1_84_0)
target_link_libraries(pvz2native ${CMAKE_DL_LIBS} ZLIB::ZLIB SDL2::SDL2 SDL2::SDL2main glad dynarmic)

# M0.8.45: a linker map (pvz2native.map beside the .exe) so addresses from the
# crash black box and the sampling profiler can be named. No effect on code.
if(MSVC)
    target_link_options(pvz2native PRIVATE /MAP)
    target_sources(pvz2native PRIVATE src/app_icon.rc) # M0.8.71: .exe and window icon
endif()

# The zlib target is built as z.dll on Windows. Windows searches the executable
# directory for runtime DLLs, so stage it beside pvz2native.exe after every build.
if(WIN32)
    add_custom_command(
        TARGET pvz2native POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:zlib>" "$<TARGET_FILE_DIR:pvz2native>"
        COMMENT "Copying zlib runtime next to pvz2native.exe"
        VERBATIM
    )
endif()

include_directories(pvz2native PUBLIC include/)
set_target_properties(pvz2native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
if(NOT MSVC)
    target_compile_options(pvz2native PRIVATE -O3 -fno-strict-aliasing)
endif()

if(PVZ2NATIVE_BUILD_DIAGNOSTIC_TESTS)
    add_executable(pvz2native_event_log_tests
        tests/event_log_tests.cpp
        src/diagnostics/event_log.cpp
        src/diagnostics/sha256.cpp
    )
    target_include_directories(pvz2native_event_log_tests PRIVATE include/)
    target_compile_definitions(pvz2native_event_log_tests PRIVATE PVZ2_EVENT_LOG_TESTING)
    set_target_properties(pvz2native_event_log_tests PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
    )
    add_test(
        NAME pvz2native_event_log_tests
        COMMAND pvz2native_event_log_tests "${CMAKE_CURRENT_BINARY_DIR}/event-log-test-output"
    )
    add_executable(pvz2native_mummy_cards_tests tests/mummy_cards_tests.cpp src/mods/mummy_cards.cpp)
    target_include_directories(pvz2native_mummy_cards_tests PRIVATE include/)
    target_compile_definitions(pvz2native_mummy_cards_tests PRIVATE PVZ2_MUMMY_CARDS_TESTING)
    set_target_properties(pvz2native_mummy_cards_tests PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
    )
    add_test(NAME pvz2native_mummy_cards_tests COMMAND pvz2native_mummy_cards_tests)
    if(WIN32)
        add_executable(pvz2native_crash_handler_tests
            tests/crash_handler_tests.cpp
            src/diagnostics/crash_handler.cpp
        )
        target_include_directories(pvz2native_crash_handler_tests PRIVATE include/)
        set_target_properties(pvz2native_crash_handler_tests PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED ON
        )
        add_test(NAME pvz2native_crash_handler_tests COMMAND pvz2native_crash_handler_tests)
    endif()
endif()

# Link the MinGW runtime statically so the .exe runs on a machine that has no
# toolchain installed. Everything else here is already static (SDL_STATIC is
# forced on in the root CMakeLists, as are zlib/glad/dynarmic), so the only
# remaining runtime dependencies were the three GCC DLLs -- and copying the
# binary to another PC failed on exactly one of them, libwinpthread-1.dll,
# which std::thread and std::mutex pull in.
#
# 64-bit on purpose, and it has to stay that way: dynarmic ships host backends
# for x86_64, arm64 and riscv64 only. Building with -m32 makes its
# DetectArchitecture report "x86", no backend sources are compiled at all, and
# the link fails on every Dynarmic::A32::Jit symbol. A static x86_64 build runs
# on any 64-bit Windows anyway, which is what -m32 would have been for.
