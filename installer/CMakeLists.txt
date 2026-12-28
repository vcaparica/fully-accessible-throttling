# The installer: one program with the packaged mod inside it. A project of its own, because it is built
# after the mod, from the folder that tools/package.ps1 has just filled:
#   cmake -S installer -B build-setup -G Ninja -DCMAKE_BUILD_TYPE=Release -DPAYLOAD_DIR=dist/FullyAccessibleThrottling
cmake_minimum_required(VERSION 3.25)
project(FullyAccessibleThrottlingSetup LANGUAGES CXX RC)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
# The same source gives the same bytes, so that two builds can be compared.
add_compile_options(/utf-8 /Brepro "$<$<COMPILE_LANGUAGE:CXX>:/EHsc;/W4>")
add_link_options(/Brepro)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../version.txt" SETUP_VERSION LIMIT_COUNT 1)
string(STRIP "${SETUP_VERSION}" SETUP_VERSION)

# A path that does not start at a drive is counted from the repository.
get_filename_component(PAYLOAD_DIR "${PAYLOAD_DIR}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/..")
if(NOT PAYLOAD_DIR OR NOT EXISTS "${PAYLOAD_DIR}/version.dll")
  message(FATAL_ERROR "PAYLOAD_DIR must be the packaged mod, with version.dll in it")
endif()
include(pack.cmake)

add_executable(setup WIN32 main.cpp logic.cpp setup.rc "${CMAKE_BINARY_DIR}/payload.rc" setup.manifest)
target_compile_definitions(setup PRIVATE UNICODE _UNICODE NOMINMAX SETUP_VERSION="${SETUP_VERSION}")
target_link_libraries(setup PRIVATE winhttp shell32 ole32 advapi32 user32)
set_target_properties(setup PROPERTIES OUTPUT_NAME "FullyAccessibleThrottling-${SETUP_VERSION}-Setup")
