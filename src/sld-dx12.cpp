#include "sld-dx12.hpp"
#include "sld.hpp"


namespace sld {

#if defined(_DEBUG)
    constexpr bool _is_debug = true;
#else
    constexpr bool _is_debug = false;
#endif

    static inline dx12_b32
    dx12_enum_adptr(
        IDXGIFactory6*  dxgi_factory,
        const dx12_u32  index,
        IDXGIAdapter4** dxgi_adapter
    ) {

        const HRESULT result = dxgi_factory->EnumAdapterByGpuPreference(
            index,
            DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
            IID_PPV_ARGS(dxgi_adapter)
        );

        return(SUCCEEDED(result));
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
        assert(viewport_width    > 0);
        assert(viewport_height   > 0);
        assert(back_buffer_count >= DX12_BACK_BUFFER_MIN);
        assert(back_buffer_count <= DX12_BACK_BUFFER_MAX);

        zero_memory((void*)ctx, sizeof(dx12_context));
        ctx->viewport_x        = viewport_x;
        ctx->viewport_y        = viewport_y;
        ctx->viewport_width    = viewport_width;
        ctx->viewport_height   = viewport_height;
        ctx->back_buffer_count = back_buffer_count;
        ctx->use_warp          = use_warp;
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
        
        //------------------
        // 7.)  swap chain
        //------------------
     
        ////////////////////////////////////////////////
        // OOOOOH WE'RE HALFWAY THERE, WOOOOOAAAH!
        ////////////////////////////////////////////////

        //------------------
        // 8.)  rtv descriptor heap
        //------------------

        //------------------
        // 9.)  command allocators
        //------------------

        //------------------
        // 10.) command list
        //------------------

        //------------------
        // 11.) fence and event
        //------------------

        //------------------
        // 12.) initialized = true
        //------------------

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

        //------------------
        // 3.) Release resources 
        //------------------

        // cache the pointers 
        auto& ctx_info_queue = ctx->info_queue;
        auto& ctx_device     = ctx->device; 
        auto& ctx_debug      = ctx->debug;
      
        // release everything that was initialized, in reverse order
        if (ctx_info_queue) ctx_info_queue->Release();
        if (ctx_device)         ctx_device->Release();
        if (ctx_debug)           ctx_debug->Release();

        // set pointers and initialization to null
        ctx_info_queue      = NULL;
        ctx_device          = NULL;
        ctx_debug           = NULL;
        ctx->is_initialized = FALSE;

        return(TRUE);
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
