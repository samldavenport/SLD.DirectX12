#include "sld-dx12.hpp"
#include "sld.hpp"

namespace sld {
   
#if defined(_DEBUG)
    constexpr bool _is_debug = true;
#else
    constexpr bool _is_debug = false;
#endif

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

        // 1.)  check inputs and zero memory
        assert(ctx);
        assert(window);
        assert(viewport_width    > 0);
        assert(viewport_height   > 0);
        assert(back_buffer_count >= DX12_BACK_BUFFER_MIN);
        assert(back_buffer_count <= DX12_BACK_BUFFER_MAX);

        zero_memory((void*)ctx, sizeof(dx12_context));
        dx12_u32 dxgi_factory_flags = 0;

        // 2.)  enable debug layer for debug builds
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

        // 3.) Initialize DXGI factory
        // it will be released after initialization
        // and on any error paths
        IDXGIFactory6* dxgi_factory = NULL;
        result = CreateDXGIFactory2(dxgi_factory_flags, IID_PPV_ARGS(&dxgi_factory));
        if (FAILED(result) || dxgi_factory == NULL) {
            ctx->error = dx12_error_e_failed_to_create_dxgi_factory;
            return(FALSE);
        }

        // 4.)  Find the adapter
        // 5.)  create device
        // 6.)  command queue
        // 7.)  swap chain
        // 8.)  rtv descriptor heap
        // 9.)  command allocators
        // 10.) command list
        // 11.) fence and event
        // 12.) initialized = true

        // release all temporary stuff and return
        dxgi_factory->Release();
        return(TRUE);
    }
   
    SLD_DX12_API dx12_b32
    dx12_shutdown(
        dx12_context* ctx) {
      
        assert(ctx);

        // 1.) flush
        // 2.) close fence event
        // 3.) call Release() on everything in reverse initialization order

        auto& debug = ctx->debug;
        if (debug) debug->Release();

        zero_memory((void*)ctx, sizeof(dx12_context));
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
}
