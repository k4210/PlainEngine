#include "renderer.h"
#include "log.h"

#include <d3d12.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <array>
#include <string>
#include <utility>
#include <windows.h>

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

namespace PlainEngine
{
    namespace
    {
        constexpr std::uint32_t kFrameCount = 2;
        using Microsoft::WRL::ComPtr;

        std::string HResultToString(HRESULT result)
        {
            char message[512]{};
            DWORD length = FormatMessageA(
                FORMAT_MESSAGE_FROM_SYSTEM |
                    FORMAT_MESSAGE_IGNORE_INSERTS,
                nullptr,
                static_cast<DWORD>(result),
                0,
                message,
                static_cast<DWORD>(sizeof(message)),
                nullptr);

            if (length == 0)
                return "Unknown HRESULT";

            while (length > 0 &&
                (message[length - 1] == '\n' ||
                    message[length - 1] == '\r'))
                message[--length] = '\0';

            return std::string(message, length);
        }

        void LogD3D12Messages(ID3D12Device* device)
        {
            ComPtr<ID3D12InfoQueue> infoQueue;
            if (FAILED(device->QueryInterface(IID_PPV_ARGS(&infoQueue))))
                return;

            const UINT64 count = infoQueue->GetNumStoredMessages();
            for (UINT64 index = 0; index < count; ++index)
            {
                SIZE_T length = 0;
                if (FAILED(infoQueue->GetMessageA(index, nullptr, &length)))
                    continue;

                const auto buffer = std::make_unique<char[]>(length);
                if (FAILED(infoQueue->GetMessageA(
                    index,
                    reinterpret_cast<D3D12_MESSAGE*>(buffer.get()),
                    &length)))
                    continue;

                const auto* message =
                    reinterpret_cast<const D3D12_MESSAGE*>(buffer.get());
                Error("Renderer"_id,
                    "D3D12: {}",
                    message->pDescription);
            }
            infoQueue->ClearStoredMessages();
        }

        class DirectX12Renderer final : public IRenderer
        {
        public:
            ~DirectX12Renderer() override
            {
                cleanup();
            }

            void initialize(
                std::uintptr_t nativeHandle,
                std::uint32_t width,
                std::uint32_t height) override
            {
                if (!nativeHandle || _initialized)
                    return;

                _windowHandle = reinterpret_cast<HWND>(nativeHandle);
                _width = width;
                _height = height;

                if (!createDevice() ||
                    !createCommandObjects() ||
                    !createFence() ||
                    !createSwapChain() ||
                    !createHeaps() ||
                    !createRootSignature() ||
                    !createPipeline() ||
                    !createSwapChainViews() ||
                    !createFillTexture())
                    cleanup();
            }

            void tick() override
            {
                if (!_initialized || _isMinimized || _width == 0 || _height == 0)
                    return;

                waitForFrame();
                const HRESULT allocatorResult =
                    _commandAllocator[_frameIndex]->Reset();
                if (FAILED(allocatorResult))
                {
                    Error("Renderer"_id,
                        "Resetting command allocator failed: HRESULT={:#010X}, {}",
                        static_cast<std::uint32_t>(allocatorResult),
                        HResultToString(allocatorResult));
                    return;
                }
                const HRESULT resetResult = _commandList->Reset(
                    _commandAllocator[_frameIndex].Get(),
                    nullptr);
                if (FAILED(resetResult))
                {
                    Error("Renderer"_id,
                        "Resetting command list failed: HRESULT={:#010X}, {}",
                        static_cast<std::uint32_t>(resetResult),
                        HResultToString(resetResult));
                    return;
                }

                _commandList->SetComputeRootSignature(_rootSignature.Get());
                _commandList->SetPipelineState(_pipelineState.Get());
                ID3D12DescriptorHeap* heaps[] = {_uavHeap.Get()};
                _commandList->SetDescriptorHeaps(1, heaps);
                D3D12_GPU_DESCRIPTOR_HANDLE uavHandle =
                    _uavHeap->GetGPUDescriptorHandleForHeapStart();
                _commandList->SetComputeRootDescriptorTable(0, uavHandle);

                _commandList->Dispatch(
                    (_width + 7u) / 8u,
                    (_height + 7u) / 8u,
                    1);

                D3D12_RESOURCE_BARRIER barriers[4]{};
                barriers[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                barriers[0].Transition.pResource = _fillTexture.Get();
                barriers[0].Transition.Subresource =
                    D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                barriers[0].Transition.StateBefore =
                    D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
                barriers[0].Transition.StateAfter =
                    D3D12_RESOURCE_STATE_COPY_SOURCE;
                barriers[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                barriers[1].Transition.pResource =
                    _renderTargets[_frameIndex].Get();
                barriers[1].Transition.Subresource =
                    D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                barriers[1].Transition.StateBefore =
                    D3D12_RESOURCE_STATE_PRESENT;
                barriers[1].Transition.StateAfter =
                    D3D12_RESOURCE_STATE_COPY_DEST;
                _commandList->ResourceBarrier(2, barriers);

                D3D12_TEXTURE_COPY_LOCATION source{};
                source.pResource = _fillTexture.Get();
                source.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                source.SubresourceIndex = 0;
                D3D12_TEXTURE_COPY_LOCATION destination{};
                destination.pResource = _renderTargets[_frameIndex].Get();
                destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                destination.SubresourceIndex = 0;
                _commandList->CopyTextureRegion(
                    &destination,
                    0,
                    0,
                    0,
                    &source,
                    nullptr);

                barriers[2] = barriers[0];
                std::swap(
                    barriers[2].Transition.StateBefore,
                    barriers[2].Transition.StateAfter);
                barriers[3] = barriers[1];
                std::swap(
                    barriers[3].Transition.StateBefore,
                    barriers[3].Transition.StateAfter);
                _commandList->ResourceBarrier(2, barriers + 2);

                const HRESULT closeResult = _commandList->Close();
                if (FAILED(closeResult))
                {
                    Error("Renderer"_id,
                        "Closing command list failed: HRESULT={:#010X}, {}",
                        static_cast<std::uint32_t>(closeResult),
                        HResultToString(closeResult));
                    LogD3D12Messages(_device.Get());
                    return;
                }

                ID3D12CommandList* executeList[] = {_commandList.Get()};
                _commandQueue->ExecuteCommandLists(1, executeList);

                const HRESULT presentResult = _swapChain->Present(1, 0);
                if (FAILED(presentResult))
                {
                    Error("Renderer"_id,
                        "Presenting the swap chain failed: HRESULT={:#010X}, {}",
                        static_cast<std::uint32_t>(presentResult),
                        HResultToString(presentResult));
                    const HRESULT removedReason =
                        _device->GetDeviceRemovedReason();
                    Error("Renderer"_id,
                        "D3D12 device removed: HRESULT={:#010X}, {}",
                        static_cast<std::uint32_t>(removedReason),
                        HResultToString(removedReason));
                    LogD3D12Messages(_device.Get());
                    return;
                }

                ++_nextFenceValue;
                if (FAILED(_commandQueue->Signal(
                    _fence.Get(), _nextFenceValue)))
                    return;
                _frameFenceValues[_frameIndex] = _nextFenceValue;
                _frameIndex = _swapChain->GetCurrentBackBufferIndex();
            }

            void cleanup() override
            {
                if (_initialized)
                    waitForGpu();

                if (_fenceEvent)
                {
                    CloseHandle(_fenceEvent);
                    _fenceEvent = nullptr;
                }

                _initialized = false;
                _isMinimized = false;
                _width = 0;
                _height = 0;
                _windowHandle = nullptr;
                _pipelineState.Reset();
                _rootSignature.Reset();
                _uavHeap.Reset();
                _rtvHeap.Reset();
                _fillTexture.Reset();
                _renderTargets = {};
                _swapChain.Reset();
                _commandList.Reset();
                _commandAllocator = {};
                _fence.Reset();
                _commandQueue.Reset();
                _device.Reset();
                _dxgiFactory.Reset();
            }

            void onResize(std::uint32_t width, std::uint32_t height) override
            {
                if (!_initialized)
                    return;

                if (width == 0 || height == 0)
                {
                    _isMinimized = true;
                    return;
                }

                _isMinimized = false;
                if (_width == width && _height == height)
                    return;

                waitForGpu();
                _width = width;
                _height = height;
                _renderTargets = {};
                _fillTexture.Reset();

                const HRESULT resizeResult = _swapChain->ResizeBuffers(
                    kFrameCount,
                    width,
                    height,
                    DXGI_FORMAT_R8G8B8A8_UNORM,
                    0);
                if (FAILED(resizeResult))
                {
                    Error("Renderer"_id,
                        "Resizing swap chain buffers failed: HRESULT={:#010X}, {}",
                        static_cast<std::uint32_t>(resizeResult),
                        HResultToString(resizeResult));
                    return;
                }

                _frameIndex = _swapChain->GetCurrentBackBufferIndex();
                if (!createSwapChainViews() ||
                    !createFillTexture())
                    Error("Renderer"_id, "Recreating swap chain resources failed");
            }

            void onMinimize() override
            {
                _isMinimized = true;
            }

            void onRestore() override
            {
                _isMinimized = false;
            }

        private:
            bool createDevice()
            {
                if (FAILED(CreateDXGIFactory2(
                    0,
                    IID_PPV_ARGS(&_dxgiFactory))))
                {
                    Error("Renderer"_id, "CreateDXGIFactory2 failed");
                    return false;
                }

#if defined(_DEBUG)
                ComPtr<ID3D12Debug> debug;
                if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug))))
                    debug->EnableDebugLayer();
#endif

                bool hardwareAdapterFound = false;
                for (UINT index = 0;; ++index)
                {
                    ComPtr<IDXGIAdapter1> adapter;
                    if (FAILED(_dxgiFactory->EnumAdapters1(
                        index,
                        &adapter)))
                        break;

                    DXGI_ADAPTER_DESC1 description{};
                    if (FAILED(adapter->GetDesc1(&description)) ||
                        (description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
                        continue;

                    if (SUCCEEDED(D3D12CreateDevice(
                        adapter.Get(),
                        D3D_FEATURE_LEVEL_12_0,
                        IID_PPV_ARGS(&_device))))
                    {
                        hardwareAdapterFound = true;
                        break;
                    }
                }

                if (hardwareAdapterFound)
                    return true;

                ComPtr<IDXGIAdapter> warpAdapter;
                if (FAILED(_dxgiFactory->EnumWarpAdapter(
                        IID_PPV_ARGS(&warpAdapter))))
                {
                    Error("Renderer"_id, "Creating Direct3D 12 device failed");
                    return false;
                }
                if (FAILED(D3D12CreateDevice(
                    warpAdapter.Get(),
                    D3D_FEATURE_LEVEL_11_0,
                    IID_PPV_ARGS(&_device))))
                {
                    Error("Renderer"_id, "Creating Direct3D 12 device failed");
                    return false;
                }
                return true;
            }

            bool createCommandObjects()
            {
                D3D12_COMMAND_QUEUE_DESC queueDescription{};
                queueDescription.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
                if (FAILED(_device->CreateCommandQueue(
                    &queueDescription,
                    IID_PPV_ARGS(&_commandQueue))))
                {
                    Error("Renderer"_id, "Creating command queue failed");
                    return false;
                }

                for (UINT index = 0; index < kFrameCount; ++index)
                {
                    if (FAILED(_device->CreateCommandAllocator(
                        D3D12_COMMAND_LIST_TYPE_DIRECT,
                        IID_PPV_ARGS(&_commandAllocator[index]))))
                    {
                        Error("Renderer"_id, "Creating command allocator failed");
                        return false;
                    }
                }

                if (FAILED(_device->CreateCommandList(
                    0,
                    D3D12_COMMAND_LIST_TYPE_DIRECT,
                    _commandAllocator[0].Get(),
                    nullptr,
                    IID_PPV_ARGS(&_commandList))))
                {
                    Error("Renderer"_id, "Creating command list failed");
                    return false;
                }
                _commandList->Close();
                return true;
            }

            bool createFence()
            {
                if (FAILED(_device->CreateFence(
                    0,
                    D3D12_FENCE_FLAG_NONE,
                    IID_PPV_ARGS(&_fence))))
                {
                    Error("Renderer"_id, "Creating fence failed");
                    return false;
                }
                _fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
                if (!_fenceEvent)
                {
                    Error("Renderer"_id, "Creating fence event failed");
                    return false;
                }
                return true;
            }

            bool createSwapChain()
            {
                DXGI_SWAP_CHAIN_DESC1 description{};
                description.BufferCount = kFrameCount;
                description.Width = _width;
                description.Height = _height;
                description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
                description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
                description.SampleDesc.Count = 1;

                ComPtr<IDXGISwapChain1> swapChain;
                const HRESULT result = _dxgiFactory->CreateSwapChainForHwnd(
                    _commandQueue.Get(),
                    _windowHandle,
                    &description,
                    nullptr,
                    nullptr,
                    &swapChain);
                if (FAILED(result))
                {
                    Error("Renderer"_id,
                        "Creating swap chain failed: HRESULT={:#010X}, {}",
                        static_cast<std::uint32_t>(result),
                        HResultToString(result));
                    return false;
                }
                if (FAILED(swapChain.As(&_swapChain)))
                    return false;

                _frameIndex = _swapChain->GetCurrentBackBufferIndex();
                return true;
            }

            bool createHeaps()
            {
                D3D12_DESCRIPTOR_HEAP_DESC rtvDescription{};
                rtvDescription.NumDescriptors = kFrameCount;
                rtvDescription.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
                if (FAILED(_device->CreateDescriptorHeap(
                    &rtvDescription,
                    IID_PPV_ARGS(&_rtvHeap))))
                {
                    Error("Renderer"_id, "Creating RTV heap failed");
                    return false;
                }
                _rtvDescriptorSize = _device->GetDescriptorHandleIncrementSize(
                    D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

                D3D12_DESCRIPTOR_HEAP_DESC uavDescription{};
                uavDescription.NumDescriptors = 1;
                uavDescription.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
                uavDescription.Flags =
                    D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
                if (FAILED(_device->CreateDescriptorHeap(
                    &uavDescription,
                    IID_PPV_ARGS(&_uavHeap))))
                {
                    Error("Renderer"_id, "Creating UAV heap failed");
                    return false;
                }
                _uavDescriptorSize = _device->GetDescriptorHandleIncrementSize(
                    D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
                return true;
            }

            bool createRootSignature()
            {
                D3D12_DESCRIPTOR_RANGE1 range{};
                range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
                range.NumDescriptors = 1;
                range.BaseShaderRegister = 0;
                range.RegisterSpace = 0;
                range.OffsetInDescriptorsFromTableStart =
                    D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

                D3D12_ROOT_PARAMETER1 parameter{};
                parameter.ParameterType =
                    D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
                parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
                parameter.DescriptorTable.NumDescriptorRanges = 1;
                parameter.DescriptorTable.pDescriptorRanges = &range;

                D3D12_ROOT_SIGNATURE_DESC1 description{};
                description.NumParameters = 1;
                description.pParameters = &parameter;

                D3D12_VERSIONED_ROOT_SIGNATURE_DESC versionedDescription{};
                versionedDescription.Version =
                    D3D_ROOT_SIGNATURE_VERSION_1_1;
                versionedDescription.Desc_1_1 = description;

                ComPtr<ID3DBlob> signature;
                ComPtr<ID3DBlob> errors;
                if (FAILED(D3D12SerializeVersionedRootSignature(
                    &versionedDescription,
                    &signature,
                    &errors)))
                {
                    Error("Renderer"_id, "Serializing root signature failed");
                    return false;
                }
                if (FAILED(_device->CreateRootSignature(
                    0,
                    signature->GetBufferPointer(),
                    signature->GetBufferSize(),
                    IID_PPV_ARGS(&_rootSignature))))
                {
                    Error("Renderer"_id, "Creating root signature failed");
                    return false;
                }
                return true;
            }

            bool createPipeline()
            {
                constexpr char kShaderSource[] = R"(
RWTexture2D<float4> Output : register(u0);
[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadId : SV_DispatchThreadID)
{
    uint width;
    uint height;
    Output.GetDimensions(width, height);
    if (dispatchThreadId.x >= width || dispatchThreadId.y >= height)
        return;
    Output[dispatchThreadId.xy] =
        float4(0.05f, 0.20f, 0.45f, 1.0f);
}
)";

                ComPtr<ID3DBlob> shader;
                ComPtr<ID3DBlob> errors;
                if (FAILED(D3DCompile(
                    kShaderSource,
                    sizeof(kShaderSource) - 1,
                    "PlainEngineFillColorCS",
                    nullptr,
                    nullptr,
                    "main",
                    "cs_5_1",
                    D3DCOMPILE_OPTIMIZATION_LEVEL3,
                    0,
                    &shader,
                    &errors)))
                {
                    if (errors)
                    {
                        Error("Renderer"_id, "Compiling compute shader failed: {}",
                            static_cast<const char*>(
                                errors->GetBufferPointer()));
                    }
                    else
                    {
                        Error("Renderer"_id, "Compiling compute shader failed");
                    }
                    return false;
                }

                D3D12_COMPUTE_PIPELINE_STATE_DESC description{};
                description.pRootSignature = _rootSignature.Get();
                description.CS.pShaderBytecode = shader->GetBufferPointer();
                description.CS.BytecodeLength = shader->GetBufferSize();
                if (FAILED(_device->CreateComputePipelineState(
                    &description,
                    IID_PPV_ARGS(&_pipelineState))))
                {
                    Error("Renderer"_id, "Creating compute pipeline failed");
                    return false;
                }
                return true;
            }

            bool createSwapChainViews()
            {
                D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle =
                    _rtvHeap->GetCPUDescriptorHandleForHeapStart();

                for (UINT index = 0; index < kFrameCount; ++index)
                {
                    if (FAILED(_swapChain->GetBuffer(
                        index,
                        IID_PPV_ARGS(&_renderTargets[index]))))
                    {
                        Error("Renderer"_id, "Getting swap chain buffer failed");
                        return false;
                    }

                    _device->CreateRenderTargetView(
                        _renderTargets[index].Get(),
                        nullptr,
                        rtvHandle);
                    rtvHandle.ptr += _rtvDescriptorSize;
                }
                return true;
            }

            bool createFillTexture()
            {
                D3D12_HEAP_PROPERTIES heapProperties{};
                heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;

                D3D12_RESOURCE_DESC description{};
                description.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
                description.Width = _width;
                description.Height = _height;
                description.DepthOrArraySize = 1;
                description.MipLevels = 1;
                description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                description.SampleDesc.Count = 1;
                description.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

                if (FAILED(_device->CreateCommittedResource(
                    &heapProperties,
                    D3D12_HEAP_FLAG_NONE,
                    &description,
                    D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                    nullptr,
                    IID_PPV_ARGS(&_fillTexture))))
                {
                    Error("Renderer"_id, "Creating fill texture failed");
                    return false;
                }

                D3D12_UNORDERED_ACCESS_VIEW_DESC uavDescription{};
                uavDescription.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                uavDescription.ViewDimension =
                    D3D12_UAV_DIMENSION_TEXTURE2D;
                _device->CreateUnorderedAccessView(
                    _fillTexture.Get(),
                    nullptr,
                    &uavDescription,
                    _uavHeap->GetCPUDescriptorHandleForHeapStart());

                _initialized = true;
                return true;
            }

            void waitForFrame()
            {
                const UINT64 fenceValue = _frameFenceValues[_frameIndex];
                if (!fenceValue ||
                    _fence->GetCompletedValue() >= fenceValue)
                    return;

                if (SUCCEEDED(_fence->SetEventOnCompletion(
                    fenceValue, _fenceEvent)))
                    WaitForSingleObject(_fenceEvent, INFINITE);
            }

            void waitForGpu()
            {
                if (!_commandQueue || !_fence)
                    return;

                ++_nextFenceValue;
                if (FAILED(_commandQueue->Signal(
                    _fence.Get(), _nextFenceValue)))
                    return;
                if (_fence->GetCompletedValue() >= _nextFenceValue)
                    return;
                if (SUCCEEDED(_fence->SetEventOnCompletion(
                    _nextFenceValue, _fenceEvent)))
                    WaitForSingleObject(_fenceEvent, INFINITE);
            }

            ComPtr<IDXGIFactory4> _dxgiFactory;
            ComPtr<ID3D12Device> _device;
            ComPtr<ID3D12CommandQueue> _commandQueue;
            std::array<ComPtr<ID3D12CommandAllocator>, kFrameCount>
                _commandAllocator;
            ComPtr<ID3D12GraphicsCommandList> _commandList;
            ComPtr<IDXGISwapChain3> _swapChain;
            std::array<ComPtr<ID3D12Resource>, kFrameCount> _renderTargets;
            ComPtr<ID3D12Resource> _fillTexture;
            ComPtr<ID3D12DescriptorHeap> _rtvHeap;
            ComPtr<ID3D12DescriptorHeap> _uavHeap;
            ComPtr<ID3D12RootSignature> _rootSignature;
            ComPtr<ID3D12PipelineState> _pipelineState;
            ComPtr<ID3D12Fence> _fence;
            HWND _windowHandle = nullptr;
            HANDLE _fenceEvent = nullptr;
            std::uint32_t _width = 0;
            std::uint32_t _height = 0;
            UINT _frameIndex = 0;
            UINT _rtvDescriptorSize = 0;
            UINT _uavDescriptorSize = 0;
            UINT64 _nextFenceValue = 0;
            std::array<UINT64, kFrameCount> _frameFenceValues{};
            bool _initialized = false;
            bool _isMinimized = false;
        };
    }

    std::unique_ptr<IRenderer> CreateRenderer()
    {
        return std::make_unique<DirectX12Renderer>();
    }
}
