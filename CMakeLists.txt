cmake_minimum_required(VERSION 3.25)
project(FullyAccessibleThrottling LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
option(FTA_PROBE "Logging probe and scene start, for test sessions only" OFF)
add_compile_options(/utf-8 /Brepro "$<$<COMPILE_LANGUAGE:CXX>:/EHsc>")
# The same source gives the same bytes, so that two builds can be compared.
add_link_options(/Brepro)
# Not for Tolk, which needs the full Windows headers.
set(OURS NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)

file(GLOB CORE CONFIGURE_DEPENDS src/core/*.cpp src/scenes/*.cpp src/game/game_state.cpp src/game/menu_reader.cpp)
if(CORE)
  add_library(ftcore STATIC ${CORE})
  target_include_directories(ftcore PUBLIC src)
  target_compile_definitions(ftcore PUBLIC ${OURS})
  target_compile_options(ftcore PRIVATE /W4)
endif()

enable_testing()
file(GLOB TESTS CONFIGURE_DEPENDS tests/*.cpp)
# The installer's logic is tested here; its window is built by installer/CMakeLists.txt.
add_executable(fttests ${TESTS} installer/logic.cpp)
target_include_directories(fttests PRIVATE third_party/doctest src installer)
target_compile_definitions(fttests PRIVATE FTA_ROOT="${CMAKE_SOURCE_DIR}")
if(CORE)
  target_link_libraries(fttests PRIVATE ftcore)
endif()
add_test(NAME fttests COMMAND fttests)

file(GLOB MOD CONFIGURE_DEPENDS src/*.cpp src/proxy/*.cpp src/game/*.cpp)
list(FILTER MOD EXCLUDE REGEX "(game_state|menu_reader).cpp$")
file(GLOB MINHOOK third_party/minhook/src/*.c third_party/minhook/src/hde/hde32.c)
add_library(minhook STATIC ${MINHOOK})
target_include_directories(minhook PUBLIC third_party/minhook/include)

# Tolk stays a library of its own, as its licence (LGPL) asks.
file(GLOB TOLK third_party/tolk/src/*.cpp third_party/tolk/src/*.c)
add_library(Tolk SHARED ${TOLK})
target_compile_definitions(Tolk PRIVATE _EXPORTING UNICODE)
target_link_libraries(Tolk PRIVATE user32 ole32 oleaut32)
set_target_properties(Tolk PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/deploy/A11y")
add_custom_command(TARGET Tolk POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/third_party/tolk/lib/nvdaControllerClient32.dll" "${CMAKE_BINARY_DIR}/deploy/A11y")

add_library(ftaccess SHARED ${MOD} src/proxy/version.def)
target_link_libraries(ftaccess PRIVATE ftcore minhook opengl32 user32 gdi32)
set_target_properties(ftaccess PROPERTIES OUTPUT_NAME version
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/deploy")
# Every time, not only when the code changed: a new text alone must arrive too.
add_custom_target(texts ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/text" "${CMAKE_BINARY_DIR}/deploy/A11y/text")
if(FTA_PROBE)
  target_compile_definitions(ftaccess PRIVATE FTA_PROBE)
endif()
