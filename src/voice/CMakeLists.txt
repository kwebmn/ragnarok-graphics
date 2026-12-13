# 3.0.26-beta.16 (the owner 13.12: «А, но только если мы активируем эту опцию в настройках и там предлагаем скачать
# модель»): uaro-voice.exe - the chat's microphone with Whisper (whisper.cpp, third_party/whisper) in a 64-bit process
# of its own; the game runs it while the microphone is on. A project of its own: whisper.cpp needs std::thread - the
# MinGW «posix» compilers (cmake/mingw-x86_64-posix.cmake), not the «win32» ones of the driver and the renderer.
# Off Windows: voice-bench, the phrases of a WAV file (a check on the host, never shipped).
cmake_minimum_required(VERSION 3.16)
project(uaro_voice LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(WHISPER_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
set(GGML_OPENMP OFF CACHE BOOL "" FORCE)   # ggml's own threads (no libgomp beside the exe)
set(GGML_CCACHE OFF CACHE BOOL "" FORCE)
set(GGML_BACKEND_DL OFF CACHE BOOL "" FORCE)
set(GGML_CPU_ALL_VARIANTS OFF CACHE BOOL "" FORCE)
if(WIN32)
    # the players' processors: AVX2, FMA, F16C (Intel since 2013, AMD since 2015) - the game asks the processor
    # before it runs this; an older one gets the chat's line saying so
    set(GGML_NATIVE OFF CACHE BOOL "" FORCE)
    set(GGML_AVX ON CACHE BOOL "" FORCE)
    set(GGML_AVX2 ON CACHE BOOL "" FORCE)
    set(GGML_FMA ON CACHE BOOL "" FORCE)
    set(GGML_F16C ON CACHE BOOL "" FORCE)
    set(GGML_BMI2 ON CACHE BOOL "" FORCE)
    # Windows 7's functions only (the MinGW headers' default is 10's): ggml's thread power throttling (Windows 8's
    # SetThreadInformation, its type missing in these headers) left out - main.cpp asks Windows 10's process-wide one
    # by name instead
    add_compile_definitions(_WIN32_WINNT=0x0601)
endif()
add_subdirectory(${ROOT}/third_party/whisper whisper EXCLUDE_FROM_ALL)
# whisper.cpp's one attribute MinGW does not take (a visibility on a Windows build): no warning in the gate
target_compile_options(whisper PRIVATE -Wno-attributes)

set(VOICE_CORE ${ROOT}/src/core/voice_cut.cpp ${ROOT}/src/core/voice_text.cpp ${ROOT}/src/core/voice_pipe.cpp
               ${ROOT}/src/core/voice_model.cpp ${ROOT}/src/core/sha256.cpp ${ROOT}/src/core/voice_lang.cpp)
if(WIN32)
    enable_language(RC)
    # 3.0.26-beta.17: the check clip in the exe (selftest.rc; its file found by the include path)
    add_executable(uaro-voice WIN32 main.cpp download.cpp listen.cpp recognizer.cpp selftest.rc ${VOICE_CORE})
    target_include_directories(uaro-voice PRIVATE ${ROOT}/src ${ROOT}/third_party/voice_selftest)
    target_compile_definitions(uaro-voice PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
    target_compile_options(uaro-voice PRIVATE -Wall -Wextra)
    target_link_libraries(uaro-voice PRIVATE whisper winmm winhttp)
    target_link_options(uaro-voice PRIVATE -static -static-libgcc -static-libstdc++ -s -municode)
else()
    add_executable(voice-bench bench.cpp listen.cpp recognizer.cpp ${VOICE_CORE})
    target_include_directories(voice-bench PRIVATE ${ROOT}/src)
    target_compile_options(voice-bench PRIVATE -Wall -Wextra)
    target_link_libraries(voice-bench PRIVATE whisper)
endif()
