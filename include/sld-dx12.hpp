#ifndef SLD_DX12_HPP
#define SLD_DX12_HPP

#include "d3d12.h"
#include "d3dcommon.h"
#ifndef WIN32_LEAN_AND_MEAN
#   define WIN32_LEAN_AND_MEAN
#endif 

#include <Windows.h>
#include <directx/d3d12sdklayers.h>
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
# define SLD_DX12_INLINE static inline

#define SLD_DX12_INPUT_ELEMENT_MAX 8

// source: https://www.3dgep.com/learning-directx-12-1/

namespace sld {

    using dx12_handle            = HANDLE;
    using dx12_window            = HWND;
    using dx12_fence             = ID3D12Fence;
    using dx12_device            = ID3D12Device4; 
    using dx12_command_queue     = ID3D12CommandQueue; 
    using dx12_swap_chain        = IDXGISwapChain4;
    using dx12_resource          = ID3D12Resource;  
    using dx12_command_list      = ID3D12GraphicsCommandList4;
    using dx12_command_allocator = ID3D12CommandAllocator;
    using dx12_descriptor_heap   = ID3D12DescriptorHeap;
    using dx12_debug             = ID3D12Debug;
    using dx12_info_queue        = ID3D12InfoQueue;
    using dx12_pipeline_state    = ID3D12PipelineState;
    using dx12_root_signature    = ID3D12RootSignature;
    using dx12_blob              = ID3DBlob;

    using dx12_b32           = BOOL;
    using dx12_s16           = INT16;
    using dx12_s32           = INT32;
    using dx12_s64           = INT64;
    using dx12_u16           = UINT16;
    using dx12_u32           = UINT32;
    using dx12_u64           = UINT64;
    using dx12_f32           = FLOAT;
    using dx12_f64           = DOUBLE;
    using dx12_void          = VOID;
    using dx12_error_s32     = s32;
    using dx12_color_f32     = color_rgba_f32;
    using dx12_color_u32     = color_rgba_u32;
    using dx12_data_type_u32 = u32;

    inline constexpr dx12_u32 DX12_BACK_BUFFER_MIN = 2;
    inline constexpr dx12_u32 DX12_BACK_BUFFER_MAX = 3;

    // the swap chain's back buffer format, which pipelines drawing to it (like imgui's) need
    inline constexpr DXGI_FORMAT DX12_BACK_BUFFER_FORMAT = DXGI_FORMAT_R8G8B8A8_UNORM;

    enum dx12_error_e_ {
        dx12_error_e_none                                =  0,
        dx12_error_e_context_invalid                     = -1,
        dx12_error_e_failed_to_get_debug_interface       = -2,
        dx12_error_e_failed_to_create_dxgi_factory       = -3,
        dx12_error_e_failed_to_find_warp_adapter         = -4,
        dx12_error_e_failed_to_find_adapter              = -5,
        dx12_error_e_failed_to_create_device             = -6,
        dx12_error_e_failed_to_query_device              = -7,
        dx12_error_e_failed_to_create_command_queue      = -8,
        dx12_error_e_failed_to_create_swap_chain         = -9,
        dx12_error_e_failed_to_create_rtv_heap           = -10,
        dx12_error_e_failed_to_get_buffer_for_swap_chain = -11,
        dx12_error_e_failed_to_create_command_allocator  = -12,
        dx12_error_e_failed_to_create_command_list       = -13,
        dx12_error_e_failed_to_create_fence              = -14,
        dx12_error_e_failed_to_create_fence_event        = -15,
        dx12_error_e_failed_to_resize_buffers            = -16,
        dx12_error_e_failed_to_close_command_list        = -17,
        dx12_error_e_failed_to_present                   = -18,
        dx12_error_e_device_removed                      = -19,
        dx12_error_e_failed_to_serialize_root_signature  = -20,
        dx12_error_e_failed_to_create_root_signature     = -21
    };

    enum dx12_data_type_e {
        dx12_data_type_e_float_x1 = 0,
        dx12_data_type_e_float_x2 = 1,
        dx12_data_type_e_float_x3 = 2,
        dx12_data_type_e_float_x4 = 3,
    };

    struct dx12_context {
        dx12_device*            device;
        dx12_command_queue*     command_queue;
        dx12_swap_chain*        swap_chain;
        dx12_command_list*      command_list;
        dx12_descriptor_heap*   rtv_descriptor_heap;
        dx12_fence*             fence;
        dx12_debug*             debug;
        dx12_info_queue*        info_queue;
        dx12_resource*          back_buffer_array       [DX12_BACK_BUFFER_MAX];
        dx12_command_allocator* command_allocator_array [DX12_BACK_BUFFER_MAX];
        dx12_root_signature*    root_signature;
        dx12_handle             fence_event;
        dx12_u64                fence_value;
        dx12_u64                frame_fence_value_array [DX12_BACK_BUFFER_MAX];
        dx12_u32                rtv_descriptor_size;
        dx12_u32                back_buffer_index;
        dx12_u32                back_buffer_count;
        dx12_u32                viewport_x;
        dx12_u32                viewport_y;
        dx12_u32                viewport_width;
        dx12_u32                viewport_height;
        dx12_error_s32          error;
        dx12_b32                use_warp;
        dx12_b32                is_initialized;
        dx12_color_f32          clear_color;
    };

    struct dx12_shader_bytecode {
        memory shader_vertex;        
        memory shader_hull;
        memory shader_domain;
        memory shader_geometry;
        memory shader_pixel;
    };

    struct dx12_input_data_types {
        dx12_data_type_u32 types[SLD_DX12_INPUT_ELEMENT_MAX];
        char*              names[SLD_DX12_INPUT_ELEMENT_MAX];        
        u32                count; 
    };

    SLD_DX12_API dx12_b32
    dx12_initialize(
        dx12_context*     ctx,
        const dx12_window window,
        const dx12_u32    viewport_x,
        const dx12_u32    viewport_y,
        const dx12_u32    viewport_width,
        const dx12_u32    viewport_height,
        const dx12_u32    back_buffer_count,
        const dx12_b32    use_warp
    );

    SLD_DX12_API dx12_b32  dx12_shutdown              (dx12_context* ctx);
    SLD_DX12_API dx12_b32  dx12_validate              (dx12_context* ctx);
    SLD_DX12_API dx12_b32  dx12_update_viewport       (dx12_context* ctx, const dx12_u32 x, const dx12_u32 y, const dx12_u32 width, const dx12_u32 height);
    SLD_DX12_API dx12_void dx12_set_clear_color_u32   (dx12_context* ctx, const dx12_color_u32 hex_rgba);
    SLD_DX12_API dx12_void dx12_set_clear_color_f32   (dx12_context* ctx, const f32 r, const f32 g, const f32 b, const f32 a);
    SLD_DX12_API dx12_b32  dx12_render_frame          (dx12_context* ctx);
    SLD_DX12_API dx12_b32  dx12_frame_begin           (dx12_context* ctx);
    SLD_DX12_API dx12_b32  dx12_frame_end             (dx12_context* ctx);
    SLD_DX12_API dx12_void dx12_wait_for_gpu          (dx12_context* ctx);
    SLD_DX12_API dx12_b32  dx12_create_root_signature (dx12_context* ctx);

    SLD_DX12_API dx12_pipeline_state*
    dx12_create_graphics_pipeline_state(
        dx12_context*                ctx,
        const dx12_shader_bytecode*  shader_bytecode,
        const dx12_input_data_types* input_data_types
    );
}

#endif //SLD_DX12_HPP
