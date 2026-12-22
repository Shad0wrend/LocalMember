cmake_minimum_required(VERSION 3.24)
project(LocalMember LANGUAGES CXX)

find_package(VISE 0.1 CONFIG REQUIRED)

add_library(LocalMember MODULE src/plugin.cpp)
target_link_libraries(LocalMember PRIVATE vise::sdk_cpp)
target_compile_features(LocalMember PRIVATE cxx_std_20)

# Static runtime so the module does not need a separate VC redistributable.
set_property(TARGET LocalMember PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")

set_target_properties(LocalMember PROPERTIES
    PREFIX ""
    SUFFIX ".asi"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/modules"
)
