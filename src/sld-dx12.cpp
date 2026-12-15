#include "sld-dx12.hpp"
#include <directx/d3d12.h>

#define SLD_DX12_DLL_EXPORT

namespace sld {
    
    SLD_DX12_API dx12_b32 
    dx12_initialize(
        dx12_context*     ctx,
        const dx12_window window,
        const dx12_u32    viewport_x,
        const dx12_u32    viewport_y,
        const dx12_u32    viewport_width,
        const dx12_u32    viewport_height,
        const dx12_u32    back_buffer_count
    ) {
        HRESULT result = 0;


        // 1.)  check inputs
        assert(ctx);
        assert(window);
        assert(viewport_width    > 0);
        assert(viewport_height   > 0);
        assert(back_buffer_count >= DX12_BACK_BUFFER_MIN);
        assert(back_buffer_count <= DX12_BACK_BUFFER_MAX);

        // 2.)  enable debug layer for debug builds
        const bool should_enable_debug = (_DEBUG != 0);
        if (should_enable_debug) {
            auto& debug = ctx->debug;

            result = D3D12GetDebugInterface(IID_PPV_ARGS(&debug));
            if (FAILED(result)) {
                ctx->error = dx12_error_e_failed_to_get_debug_interface;
                return(false);
            } 

            debug->EnableDebugLayer();
        }

        // 3.)  DXGI factory
        // 4.)  Find the adapter
        // 5.)  create device
        // 6.)  command queue
        // 7.)  swap chain
        // 8.)  rtv descriptor heap
        // 9.)  command allocators
        // 10.) command list
        // 11.) fence and event
        // 12.) initialized = true

        return(FALSE);
    }
   
    SLD_DX12_API dx12_b32
    dx12_shutdown(
        dx12_context* ctx) {
       
        // 1.) flush
        // 2.) close fence event
        // 3.) call Release() on everything in reverse initialization order

        return(FALSE);
    }

    SLD_DX12_API dx12_void
    dx12_update_viewport(
        dx12_context*  ctx,
        const dx12_u32 x,
        const dx12_u32 y,
        const dx12_u32 width,
        const dx12_u32 height) {
    
        // 1.) flush
        // 2.) release back buffer array entries
        // 3.) reset frame fence values
        // 4.) call resize buffers
        // 5.) re-read back buffer index, then redo init step 8
        //
        // resize is not needed if only x/y changes
    }

};
