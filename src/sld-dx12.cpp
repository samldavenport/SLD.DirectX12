#include "sld-dx12.hpp"
#include "sld.hpp"
#include <directx/d3d12.h>
#include <directx/dxgiformat.h>

namespace sld {

#if defined(_DEBUG)
    constexpr bool _is_debug = true;
#else
    constexpr bool _is_debug = false;
#endif

    SLD_DX12_INLINE dx12_b32
    dx12_enum_adptr(
        IDXGIFactory6*  dxgi_factory,
        const dx12_u32  index,
        IDXGIAdapter4** dxgi_adapter) {

        const HRESULT result = dxgi_factory->EnumAdapterByGpuPreference(
            index,
            DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
            IID_PPV_ARGS(dxgi_adapter)
        );

        return(SUCCEEDED(result));
    }
   
    SLD_DX12_INLINE dx12_b32
    dx12_create_back_buffer_rtvs(
        dx12_context* ctx) {

        auto& ctx_rtv_descriptor = ctx->rtv_descriptor_heap;
        auto& ctx_swap_chain     = ctx->swap_chain; 
        auto& ctx_device         = ctx->device;

        D3D12_CPU_DESCRIPTOR_HANDLE rtv_handle = ctx_rtv_descriptor->GetCPUDescriptorHandleForHeapStart();

        for (dx12_u32 i_buffer = 0;
                      i_buffer < ctx->back_buffer_count;
                    ++i_buffer) {

            auto& back_buffer = ctx->back_buffer_array[i_buffer];

            const HRESULT result = ctx_swap_chain->GetBuffer(i_buffer, IID_PPV_ARGS(&back_buffer));
            if (FAILED(result)) return(FALSE);

            // NULL desc: the view takes its format from the buffer itself
            ctx_device->CreateRenderTargetView(back_buffer, NULL, rtv_handle);

            rtv_handle.ptr += ctx->rtv_descriptor_size;
        }

        return(TRUE);
    }

    SLD_DX12_INLINE dx12_u64
    dx12_signal_fence(
        dx12_context* ctx) {

        const dx12_u64 fence_value_for_signal = ++ctx->fence_value;

        auto& cmd_queue = ctx->command_queue;
        auto& fence     = ctx->fence;

        const HRESULT result = cmd_queue->Signal(
            fence,
            fence_value_for_signal
        );

        assert(SUCCEEDED(result));

        return(fence_value_for_signal);
    }

    SLD_DX12_INLINE dx12_void
    dx12_wait_for_fence_value(
        dx12_context*  ctx,
        const dx12_u64 value) {

        auto& fence = ctx->fence;

        if (fence->GetCompletedValue() < value) {

            const HRESULT result = fence->SetEventOnCompletion(value, ctx->fence_event);
            assert(SUCCEEDED(result));

            WaitForSingleObject(ctx->fence_event, INFINITE); 
        }
    }

    SLD_DX12_INLINE dx12_void
    dx12_flush(
        dx12_context* ctx) {

        const dx12_u64 fence_value = dx12_signal_fence(ctx);

        dx12_wait_for_fence_value(ctx, fence_value);
    }

    SLD_DX12_API dx12_b32 
    dx12_initialize(
        dx12_context*     ctx,
        const dx12_window window,
        const dx12_u32    viewport_x,
        const dx12_u32    viewport_y,
        const dx12_u32    viewport_width,
        const dx12_u32    viewport_height,
        const dx12_u32    back_buffer_count,
        const dx12_b32    use_warp) {

        HRESULT result = 0;

        //------------------
        // 1.)  check inputs and initialize memory
        //------------------

        assert(ctx);
        assert(window);
        assert(back_buffer_count >= DX12_BACK_BUFFER_MIN);
        assert(back_buffer_count <= DX12_BACK_BUFFER_MAX);

        sld_zero_ptr(ctx);
        ctx->viewport_x        = viewport_x;
        ctx->viewport_y        = viewport_y;
        ctx->viewport_width    = viewport_width;
        ctx->viewport_height   = viewport_height;
        ctx->back_buffer_count = back_buffer_count;
        ctx->use_warp          = use_warp;
        ctx->fence_value       = 0;
        dx12_u32 dxgi_factory_flags = 0;

        //------------------
        // 2.)  enable debug layer for debug builds
        //------------------

        if (_is_debug) {
            auto& debug = ctx->debug;

            result = D3D12GetDebugInterface(IID_PPV_ARGS(&debug));
            if (FAILED(result)) {
                ctx->error = dx12_error_e_failed_to_get_debug_interface;
                return(FALSE);
            } 

            debug->EnableDebugLayer();

            // set other stuff that implies a debug build
            dxgi_factory_flags |= DXGI_CREATE_FACTORY_DEBUG;
        }

        //------------------
        // 3.) Initialize DXGI factory
        //------------------

        // the factory will be released after initialization
        // and on any error paths
        IDXGIFactory6* dxgi_factory = NULL;
        result = CreateDXGIFactory2(dxgi_factory_flags, IID_PPV_ARGS(&dxgi_factory));
        if (FAILED(result) || dxgi_factory == NULL) {
            ctx->error = dx12_error_e_failed_to_create_dxgi_factory;
            dx12_shutdown(ctx);
            return(FALSE);
        }

        //------------------
        // 4.)  Find the adapter
        //------------------

        IDXGIAdapter4* dxgi_adapter = NULL;
        if (use_warp) {
           
            result = dxgi_factory->EnumWarpAdapter(IID_PPV_ARGS(&dxgi_adapter));
            if (FAILED(result)) {
                dxgi_factory->Release();
                ctx->error = dx12_error_e_failed_to_find_warp_adapter;
                dx12_shutdown(ctx);
                return(FALSE); 
            }
        }
        else {
            for (
                dx12_u32 i_adapter = 0;
                dx12_enum_adptr(dxgi_factory, i_adapter, &dxgi_adapter);
                ++i_adapter
            ) {

                DXGI_ADAPTER_DESC3 desc;
                dxgi_adapter->GetDesc3(&desc);

                // skip software adapters, and check the adapter can make a device
                // without actually creating one (nullptr out param)
                const bool is_software = (desc.Flags & DXGI_ADAPTER_FLAG3_SOFTWARE) != 0;
                if (!is_software && SUCCEEDED(D3D12CreateDevice(
                        dxgi_adapter, D3D_FEATURE_LEVEL_11_0,
                        __uuidof(ID3D12Device), nullptr))) {
                    break;
                }

                dxgi_adapter->Release();
                dxgi_adapter = NULL;
            }

            if (dxgi_adapter == NULL) {
                dxgi_factory->Release();
                ctx->error = dx12_error_e_failed_to_find_adapter;
                dx12_shutdown(ctx);
                return(FALSE);
            }
        }
        assert(dxgi_adapter);

        //------------------
        // 5.)  create device
        //------------------
        
        result = D3D12CreateDevice(
            dxgi_adapter,
            D3D_FEATURE_LEVEL_11_0,
            IID_PPV_ARGS(&ctx->device)
        );
        auto& device = ctx->device;

        // whatever the result, we don't need the adapter anymore
        dxgi_adapter->Release();
        dxgi_adapter = NULL;

        if (FAILED(result)) {
            dxgi_factory->Release();
            ctx->error = dx12_error_e_failed_to_create_device; 
            dx12_shutdown(ctx);
            return(FALSE);
        }

        // set debug breaks for severe messages
        if (_is_debug) {

            auto& info_queue = ctx->info_queue;
            result = device->QueryInterface(IID_PPV_ARGS(&info_queue)); 
            if (FAILED(result)) {
                dxgi_factory->Release();
                ctx->error = dx12_error_e_failed_to_query_device;
                dx12_shutdown(ctx);
                return(FALSE);
            }

            info_queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
            info_queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR,      TRUE);
            info_queue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING,    TRUE);
        }

        //------------------
        // 6.)  command queue
        //------------------
        
        D3D12_COMMAND_QUEUE_DESC cmd_queue_desc;
        sld_zero_struct(cmd_queue_desc);
        cmd_queue_desc.Type     = D3D12_COMMAND_LIST_TYPE_DIRECT; 
        cmd_queue_desc.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
        cmd_queue_desc.Flags    = D3D12_COMMAND_QUEUE_FLAG_NONE;
        cmd_queue_desc.NodeMask = 0;

        auto& cmd_queue = ctx->command_queue;

        result = device->CreateCommandQueue(
            &cmd_queue_desc,
            IID_PPV_ARGS(&cmd_queue)
        );

        if (FAILED(result)) {
            ctx->error = dx12_error_e_failed_to_create_command_queue;
            dxgi_factory->Release();
            dx12_shutdown(ctx);
            return(FALSE);
        }

        ////////////////////////////////////////////////
        // OOOOOH WE'RE HALFWAY THERE, WOOOOOAAAH!
        ////////////////////////////////////////////////

        //------------------
        // 7.)  swap chain
        //------------------
      
        DXGI_SWAP_CHAIN_DESC1 swap_chain_desc;
        sld_zero_struct(swap_chain_desc);
        swap_chain_desc.Width       = viewport_width;
        swap_chain_desc.Height      = viewport_height;
        swap_chain_desc.Format      = DX12_BACK_BUFFER_FORMAT;
        swap_chain_desc.SampleDesc  = {1,0};
        swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swap_chain_desc.Scaling     = DXGI_SCALING_STRETCH;
        swap_chain_desc.SwapEffect  = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        swap_chain_desc.AlphaMode   = DXGI_ALPHA_MODE_UNSPECIFIED;
        swap_chain_desc.Flags       = 0;
        swap_chain_desc.BufferCount = ctx->back_buffer_count;

        // NOTE(SLD): CreateSwapChainForHwnd arrived in DXGI 1.2, when
        // IDXGISwapChain1 was the newest swap chain interface. Once a
        // COM method ships, Microsoft never changes its signature,
        // because existing programs depend on it. So newer versions
        // are reached through QueryInterface instead of new return types.
        // It's the same pattern as the device and the info queue.
        IDXGISwapChain1* tmp_swap_chain;
        
        // create the swap chain for this window
        result = dxgi_factory->CreateSwapChainForHwnd(
            cmd_queue,
            window,
            &swap_chain_desc,
            NULL,
            NULL,
            &tmp_swap_chain
        );

        auto& swap_chain = ctx->swap_chain;

        if (SUCCEEDED(result)) {

            // handle Alt+Enter manually if desired
            dxgi_factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);
       
            // switch over to our actual swap chain
            result = tmp_swap_chain->QueryInterface(IID_PPV_ARGS(&swap_chain));
        
            // we don't need the tmp swap chain anymore
            tmp_swap_chain->Release(); 
        }

        // no matter the result, we don't need the factory anymore
        dxgi_factory->Release();

        if (FAILED(result)) {
            ctx->error = dx12_error_e_failed_to_create_swap_chain;
            dx12_shutdown(ctx);
            return(FALSE);
        }

        //last for this step, set the current buffer index
        ctx->back_buffer_index = swap_chain->GetCurrentBackBufferIndex();

        //------------------
        // 8.)  rtv descriptor heap
        //------------------
        
        D3D12_DESCRIPTOR_HEAP_DESC descriptor_heap_desc;
        sld_zero_struct(descriptor_heap_desc);
        descriptor_heap_desc.NumDescriptors = back_buffer_count;
        descriptor_heap_desc.Type           = D3D12_DESCRIPTOR_HEAP_TYPE_RTV; 

        auto& rtv_descriptor_heap = ctx->rtv_descriptor_heap;

        result = device->CreateDescriptorHeap(
            &descriptor_heap_desc,
            IID_PPV_ARGS(&rtv_descriptor_heap)
        );

        if (FAILED(result)) {
            ctx->error = dx12_error_e_failed_to_create_rtv_heap;
            dx12_shutdown(ctx);
            return(FALSE);
        }

        // set the descriptor size
        ctx->rtv_descriptor_size = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        assert(ctx->rtv_descriptor_size != 0);
      
        // create the buffers
        const dx12_b32 did_create_buffers = dx12_create_back_buffer_rtvs(ctx);
        if (!did_create_buffers) {
            ctx->error = dx12_error_e_failed_to_get_buffer_for_swap_chain;
            dx12_shutdown(ctx);
            return(FALSE);
        }

        //------------------
        // 9.)  command allocators
        //------------------

        for (
            dx12_u32 i_alctr = 0;
                     i_alctr < back_buffer_count;
                   ++i_alctr) {

            auto& alctr = ctx->command_allocator_array[i_alctr];

            result = device->CreateCommandAllocator(
                D3D12_COMMAND_LIST_TYPE_DIRECT,
                IID_PPV_ARGS(&alctr)
            );
        
            if (FAILED(result)) {
                ctx->error = dx12_error_e_failed_to_create_command_allocator;
                dx12_shutdown(ctx);
                return(FALSE);
            }
        }

        //------------------
        // 10.) command list
        //------------------
     
        auto& cmd_list  = ctx->command_list;        

        result = device->CreateCommandList1(
            0,
            D3D12_COMMAND_LIST_TYPE_DIRECT,
            D3D12_COMMAND_LIST_FLAG_NONE,
            IID_PPV_ARGS(&cmd_list)
        );

        if (FAILED(result)) {
            ctx->error = dx12_error_e_failed_to_create_command_list;
            dx12_shutdown(ctx);
            return(FALSE);
        }

        //------------------
        // 11.) fence and event
        //------------------

        auto& fence = ctx->fence;

        result = device->CreateFence(
            0,
            D3D12_FENCE_FLAG_NONE,
            IID_PPV_ARGS(&fence)
        );

        if (FAILED(result)) {
            ctx->error = dx12_error_e_failed_to_create_fence;
            dx12_shutdown(ctx);
            return(FALSE);
        }

        auto& fence_event = ctx->fence_event;

        fence_event = CreateEvent(NULL, FALSE, FALSE, NULL);

        if (fence_event == NULL) {
            ctx->error = dx12_error_e_failed_to_create_fence_event;
            dx12_shutdown(ctx);
            return(FALSE);
        }

        //------------------
        // 12.) initialized = true
        //------------------

        // fucking finally...
        ctx->is_initialized = true;
        return(TRUE);
    }
   
    SLD_DX12_API dx12_b32
    dx12_shutdown(
        dx12_context* ctx) {
      
        assert(ctx);

        //------------------
        // 1.) flush
        //------------------
        
        const dx12_b32 should_flush = (
            ctx->command_queue &&
            ctx->fence         &&
            ctx->fence_event
        );
        if (should_flush) dx12_flush(ctx);

        //------------------
        // 2.) close fence event
        //------------------

        if (ctx->fence_event) CloseHandle(ctx->fence_event);
        ctx->fence_event = NULL;

        //------------------
        // 3.) Release resources 
        //------------------

        // cache the pointers 
        auto& ctx_fence      = ctx->fence;
        auto& ctx_cmd_list   = ctx->command_list;
        auto& ctx_allocators = ctx->command_allocator_array;
        auto& ctx_buffers    = ctx->back_buffer_array;
        auto& ctx_desc_heap  = ctx->rtv_descriptor_heap;
        auto& ctx_swap_chain = ctx->swap_chain;
        auto& ctx_cmd_queue  = ctx->command_queue;
        auto& ctx_info_queue = ctx->info_queue;
        auto& ctx_device     = ctx->device; 
        auto& ctx_debug      = ctx->debug;
      
        // release everything that was initialized, in reverse order
        if (ctx_fence)       ctx_fence->Release();
        if (ctx_cmd_list) ctx_cmd_list->Release();
        for (
            dx12_u32 i_resource = 0;
                     i_resource < DX12_BACK_BUFFER_MAX;
                   ++i_resource) {

            auto& alctr  = ctx_allocators [i_resource]; 
            auto& buffer = ctx_buffers    [i_resource];
            if (alctr) {
                alctr->Release();
                alctr = NULL;
            }
            if (buffer) {
                buffer->Release();
                buffer = NULL;
            }
        }
        if (ctx_desc_heap)   ctx_desc_heap->Release();
        if (ctx_swap_chain) ctx_swap_chain->Release();
        if (ctx_cmd_queue)   ctx_cmd_queue->Release();
        if (ctx_info_queue) ctx_info_queue->Release();
        if (ctx_device)         ctx_device->Release();
        if (ctx_debug)           ctx_debug->Release();

        // set pointers and initialization to null
        ctx_fence           = NULL;
        ctx_cmd_list        = NULL;
        ctx_desc_heap       = NULL;
        ctx_swap_chain      = NULL;
        ctx_cmd_queue       = NULL;
        ctx_info_queue      = NULL;
        ctx_device          = NULL;
        ctx_debug           = NULL;
        ctx->is_initialized = FALSE;

        return(TRUE);
    }

    SLD_DX12_API dx12_b32
    dx12_validate(
        dx12_context* ctx) {

        assert(ctx);

        dx12_b32 is_valid = true;
        is_valid &= (ctx->device              != NULL);
        is_valid &= (ctx->command_queue       != NULL);
        is_valid &= (ctx->swap_chain          != NULL);
        is_valid &= (ctx->command_list        != NULL);
        is_valid &= (ctx->rtv_descriptor_heap != NULL);
        is_valid &= (ctx->fence               != NULL);
        is_valid &= (_is_debug ? ctx->debug      != NULL : TRUE);
        is_valid &= (_is_debug ? ctx->info_queue != NULL : TRUE);
        is_valid &= (ctx->fence_event         != NULL);
        is_valid &= (ctx->rtv_descriptor_size != 0);
        is_valid &= (ctx->back_buffer_index   < ctx->back_buffer_count);
        is_valid &= (ctx->back_buffer_count   <= DX12_BACK_BUFFER_MAX);
        is_valid &= (ctx->back_buffer_count   >= DX12_BACK_BUFFER_MIN);
        is_valid &= (ctx->viewport_width      != 0);
        is_valid &= (ctx->viewport_height     != 0);
        is_valid &= (ctx->is_initialized      == TRUE);
   
        for (
            dx12_u32 i_resource = 0;
                     i_resource < ctx->back_buffer_count;
                   ++i_resource) {

            is_valid &= (ctx->back_buffer_array       [i_resource] != NULL);
            is_valid &= (ctx->command_allocator_array [i_resource] != NULL);
        }

        ctx->error = is_valid 
            ? dx12_error_e_context_invalid
            : dx12_error_e_none; 

        return(is_valid);
    }

    SLD_DX12_API dx12_b32 
    dx12_update_viewport(
        dx12_context*  ctx,
        const dx12_u32 x,
        const dx12_u32 y,
        const dx12_u32 width,
        const dx12_u32 height) {

        if (!dx12_validate(ctx)) return(FALSE);

        ctx->error      = dx12_error_e_none;
        ctx->viewport_x = x;
        ctx->viewport_y = y;

        const bool size_changed = (
            ctx->viewport_width  != width ||
            ctx->viewport_height != height
        );

        if (!size_changed) return(TRUE);

        ctx->viewport_width  = width;
        ctx->viewport_height = height;

        //------------------
        // 1.) flush
        //------------------

        dx12_flush(ctx);
        
        for (
            dx12_u32 i_resource = 0;
                     i_resource < ctx->back_buffer_count;
                   ++i_resource) {

            //------------------
            // 2.) release back buffer array entries
            //------------------
        
            auto& buffer = ctx->back_buffer_array[i_resource];
            if (buffer) {
                buffer->Release();
                buffer = NULL;
            }

            //------------------
            // 3.) reset frame fence values
            //------------------

            ctx->frame_fence_value_array[i_resource] = ctx->fence_value;
        }

        //------------------
        // 4.) resize buffers
        //------------------

        auto& ctx_swap_chain = ctx->swap_chain;
       
        DXGI_SWAP_CHAIN_DESC1 swap_chain_desc;
        ctx_swap_chain->GetDesc1(&swap_chain_desc);
       
        // resize the buffers using the same flags and format
        const HRESULT result = ctx_swap_chain->ResizeBuffers(
            ctx->back_buffer_count,
            ctx->viewport_width,
            ctx->viewport_height,
            DXGI_FORMAT_UNKNOWN,        
            swap_chain_desc.Flags
        );     

        if (FAILED(result)) {
            ctx->error = dx12_error_e_failed_to_resize_buffers;
            return(FALSE);
        }

        //------------------
        // 5.) re-read back buffer index, then redo init step 8
        //------------------

        ctx->back_buffer_index = ctx_swap_chain->GetCurrentBackBufferIndex();

        const dx12_b32 did_create_buffers = dx12_create_back_buffer_rtvs(ctx);
        if (!did_create_buffers) {
            ctx->error = dx12_error_e_failed_to_get_buffer_for_swap_chain;
        }

        return(ctx->error == dx12_error_e_none);
    }
    
    SLD_DX12_API dx12_void
    dx12_set_clear_color_u32(
        dx12_context*        ctx,
        const dx12_color_u32 hex_rgba) {

        if (!dx12_validate(ctx)) return;

        ctx->clear_color = dx12_color_f32(hex_rgba.hex); 
    }

    SLD_DX12_API dx12_void
    dx12_set_clear_color_f32(
        dx12_context*        ctx,
        const dx12_color_f32 color_f32) {

        if (!dx12_validate(ctx)) return;

        ctx->clear_color = color_f32;
    }

    SLD_DX12_API dx12_b32
    dx12_render_frame(
        dx12_context* ctx) {

        if (!dx12_frame_begin(ctx)) return(FALSE);
        return(dx12_frame_end(ctx));
    }

    SLD_DX12_API dx12_b32
    dx12_frame_begin(
        dx12_context* ctx) {

        if (!dx12_validate(ctx)) return(FALSE);
        ctx->error = dx12_error_e_none;

        // cache the pointers
        auto& ctx_cmd_list     = ctx->command_list;
        auto& ctx_rtv_heap     = ctx->rtv_descriptor_heap;
        auto& ctx_allocators   = ctx->command_allocator_array;
        auto& ctx_buffers      = ctx->back_buffer_array;
        auto& ctx_fence_values = ctx->frame_fence_value_array;

        const dx12_u32 frame_index = ctx->back_buffer_index;
        auto&          allocator   = ctx_allocators [frame_index];
        auto&          back_buffer = ctx_buffers    [frame_index];

        //------------------
        // 1.) wait until the gpu is done with this frame's last use
        //------------------

        dx12_wait_for_fence_value(ctx, ctx_fence_values[frame_index]);

        //------------------
        // 2.) reset the allocator and point the list at it
        //------------------

        allocator->Reset();
        ctx_cmd_list->Reset(allocator, NULL);

        //------------------
        // 3.) present -> render target
        //------------------

        const D3D12_RESOURCE_BARRIER to_render_target = CD3DX12_RESOURCE_BARRIER::Transition(
            back_buffer,
            D3D12_RESOURCE_STATE_PRESENT,
            D3D12_RESOURCE_STATE_RENDER_TARGET);

        ctx_cmd_list->ResourceBarrier(1, &to_render_target);

        //------------------
        // 4.) clear
        //------------------

        // this frame's rtv is at slot frame_index in the heap
        D3D12_CPU_DESCRIPTOR_HANDLE rtv_handle = ctx_rtv_heap->GetCPUDescriptorHandleForHeapStart();
        rtv_handle.ptr += (SIZE_T)frame_index * ctx->rtv_descriptor_size;

        ctx_cmd_list->ClearRenderTargetView(
            rtv_handle,
            (FLOAT*)&ctx->clear_color,
            0,
            NULL
        );

        //------------------
        // 5.) bind the back buffer, viewport and scissor for whatever draws next
        //------------------

        ctx_cmd_list->OMSetRenderTargets(1, &rtv_handle, FALSE, NULL);

        const CD3DX12_VIEWPORT viewport(
            (FLOAT)ctx->viewport_x,
            (FLOAT)ctx->viewport_y,
            (FLOAT)ctx->viewport_width,
            (FLOAT)ctx->viewport_height
        );
        const CD3DX12_RECT scissor(
            (LONG)ctx->viewport_x,
            (LONG)ctx->viewport_y,
            (LONG)(ctx->viewport_x + ctx->viewport_width),
            (LONG)(ctx->viewport_y + ctx->viewport_height)
        );
        ctx_cmd_list->RSSetViewports    (1, &viewport);
        ctx_cmd_list->RSSetScissorRects (1, &scissor);

        return(ctx->error == dx12_error_e_none);
    }

    SLD_DX12_API dx12_b32
    dx12_frame_end(
        dx12_context* ctx) {

        if (!dx12_validate(ctx)) return(FALSE);
        ctx->error = dx12_error_e_none;

        // cache the pointers
        auto& ctx_cmd_queue    = ctx->command_queue;
        auto& ctx_cmd_list     = ctx->command_list;
        auto& ctx_swap_chain   = ctx->swap_chain;
        auto& ctx_buffers      = ctx->back_buffer_array;
        auto& ctx_fence_values = ctx->frame_fence_value_array;

        const dx12_u32 frame_index = ctx->back_buffer_index;
        auto&          back_buffer = ctx_buffers [frame_index];

        //------------------
        // 1.) render target -> present
        //------------------

        const D3D12_RESOURCE_BARRIER to_present = CD3DX12_RESOURCE_BARRIER::Transition(
            back_buffer,
            D3D12_RESOURCE_STATE_RENDER_TARGET,
            D3D12_RESOURCE_STATE_PRESENT);

        ctx_cmd_list->ResourceBarrier(1, &to_present);

        //------------------
        // 2.) close and submit
        //------------------

        HRESULT result = ctx_cmd_list->Close();
        if (FAILED(result)) {
            ctx->error = dx12_error_e_failed_to_close_command_list;
            return(FALSE);
        }

        ID3D12CommandList* cmd_lists[] = { ctx_cmd_list };
        ctx_cmd_queue->ExecuteCommandLists(1, cmd_lists);

        // remember when the gpu will be done with this frame's allocator and buffer
        ctx_fence_values[frame_index] = dx12_signal_fence(ctx);

        //------------------
        // 3.) present and move to the next back buffer
        //------------------

        // sync interval 1: wait for vsync
        result = ctx_swap_chain->Present(1, 0);
        if (FAILED(result)) {
            const bool device_lost =
                (result == DXGI_ERROR_DEVICE_REMOVED) ||
                (result == DXGI_ERROR_DEVICE_RESET);

            ctx->error = device_lost
                ? dx12_error_e_device_removed
                : dx12_error_e_failed_to_present;
            return(FALSE);
        }

        ctx->back_buffer_index = ctx_swap_chain->GetCurrentBackBufferIndex();

        return(ctx->error == dx12_error_e_none);
    }

    SLD_DX12_API dx12_void
    dx12_wait_for_gpu(
        dx12_context* ctx) {

        if (!dx12_validate(ctx)) return;
        dx12_flush(ctx);
    }
   
    // NOTE(SLD): as a general purpose library, the 
    // layout should be configurable by the calling
    // function
    SLD_DX12_API dx12_b32
    dx12_create_root_signature(
        dx12_context* ctx) {
        
        assert(ctx);
        assert(ctx->device);
        assert(ctx->is_initialized);

        auto& device         = ctx->device;
        auto& root_signature = ctx->root_signature;

        // set the descriptor
        D3D12_ROOT_SIGNATURE_DESC desc;
        sld_zero_struct(desc);
        desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

        // serialize the root signature
        dx12_blob* signature_blob = NULL;
        dx12_blob* error_blob     = NULL;
        HRESULT    result         = D3D12SerializeRootSignature(
            &desc,
            D3D_ROOT_SIGNATURE_VERSION_1,
            &signature_blob,
            &error_blob
        );

        if (FAILED(result)) {
            if (signature_blob) signature_blob->Release();
            if (error_blob)         error_blob->Release();
            ctx->error = dx12_error_e_failed_to_serialize_root_signature;
            return(FALSE);
        }

        // create the root signature
        result = device->CreateRootSignature(
            0,
            signature_blob->GetBufferPointer(),
            signature_blob->GetBufferSize(),
            IID_PPV_ARGS(&root_signature)
        );
        if (FAILED(result)) {
            if (signature_blob) signature_blob->Release();
            if (error_blob)         error_blob->Release();
            ctx->error = dx12_error_e_failed_to_create_root_signature;
            return(FALSE);
        }   


        return(TRUE);
    }


    void test() {

            
    }
}

