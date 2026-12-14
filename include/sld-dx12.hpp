#ifndef SLD_DX12_HPP
#define SLD_DX12_HPP

#define WIN32_LEAN_AND_MEAN

#include <Windows.h>
#include <directx/d3d12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <directx/d3dx12.h>
#include <sld.hpp>

#ifdef SLD_DX12_STATIC
#   define SLD_DX12_API
#elif defined(SLD_DX12_DLL_EXPORT)
#   define SLD_DX12_API __declspec(dllexport)
#else
#   define SLD_DX12_API __declspec(dllimport)
#endif

namespace sld {

    // source: https://www.3dgep.com/learning-directx-12-1/
    struct dx12_context {
        Microsoft::WRL::ComPtr<ID3D12Device2>      device;
        Microsoft::WRL::ComPtr<ID3D12CommandQueue> command_queue;

        u32  num_frames;
        u32  client_width;
        u32  client_height;
        bool use_warp;
        bool is_initialized;
    };

    SLD_DX12_API bool dx12_initialize (dx12_context* ctx);
};

#endif //SLD_DX12_H
