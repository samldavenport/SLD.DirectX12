cmake_minimum_required(VERSION 3.21)

project(SLD.DirectX12 VERSION 0.1.0 LANGUAGES CXX)

# exceptions are disabled, so drop the /EHsc that cmake adds by default
if(MSVC)
    string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

# SLD.Core is a submodule; skip it if a parent project already provides it
if(NOT TARGET SLD::Core)
    add_subdirectory(SLD.Core)
endif()

# d3dx12.h and the newer d3d12 headers come from vcpkg (see vcpkg.json)
find_package(directx-headers CONFIG REQUIRED)

# static for now: sld-dx12.hpp has no export macro yet, so a dll
# would export nothing and produce no import library
add_library(sld_dx12 STATIC)
add_library(SLD::DirectX12 ALIAS sld_dx12)

target_sources(sld_dx12 PRIVATE
    src/sld-dx12.cpp
    include/sld-dx12.hpp
)

target_include_directories(sld_dx12
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# put directx-headers' include/directx folder on the path ahead of the windows sdk,
# so a bare <d3d12.h> (e.g. from imgui_impl_dx12.h) finds the newer header that
# d3dx12.h needs, no matter which header a consumer includes first
get_target_property(DIRECTX_HEADERS_INCLUDE_DIR Microsoft::DirectX-Headers INTERFACE_INCLUDE_DIRECTORIES)
target_include_directories(sld_dx12 BEFORE PUBLIC ${DIRECTX_HEADERS_INCLUDE_DIR}/directx)

# sld-dx12.hpp includes the d3d12/dxgi headers, so consumers need them too
target_link_libraries(sld_dx12
    PUBLIC
        SLD::Core
        Microsoft::DirectX-Headers
        Microsoft::DirectX-Guids
        d3d12
        dxgi
        d3dcompiler
)

target_compile_features(sld_dx12 PUBLIC cxx_std_17)
set_target_properties(sld_dx12 PROPERTIES
    CXX_EXTENSIONS           OFF
    OUTPUT_NAME              "SLD.DirectX12"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
)

# the library is static, so SLD_DX12_API must expand to nothing
target_compile_definitions(sld_dx12 PUBLIC SLD_DX12_STATIC)

target_compile_definitions(sld_dx12 PRIVATE
    _HAS_EXCEPTIONS=0
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(sld_dx12 PRIVATE /EHs-)
endif()
