//----------------------------------------------------------------------------
//! @file  PostProcess.cpp
//! @brief 3D の描画に自動露出・ブルーム・星空・トーンマップを掛ける PostProcess の実装
//----------------------------------------------------------------------------
#include "PostProcess.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <string>
#include <vector>

#include <d3dcompiler.h>

#include "../Application.h"
#include "renderer.h"

namespace
{
    //============================================================================
    //! @name 下書きの画面
    //============================================================================
    //!@{

    //! 下書きの画面を塗りつぶす夜空の色（リニアの輝度）。pbrPS.hlsl の FOG_COLOR と同じ値にする
    //! 同じ値にすると、霧の掛かった遠くの形が、夜空に溶けて境目が見えなくなる
    constexpr std::array<float, 4> SKY_RADIANCE = { 0.0040f, 0.0070f, 0.0200f, 1.0f };

    //! 3D を描く画面の形式。1.0 を超える明るさ（灯りの近く）を、トーンマップの前まで残すため 16 ビットの小数にする
    constexpr DXGI_FORMAT SCENE_FORMAT = DXGI_FORMAT_R16G16B16A16_FLOAT;

    //!@}
    //============================================================================
    //! @name コンピュートシェーダーのグループの大きさ（シェーダーの GROUP_SIZE と同じ値）
    //============================================================================
    //!@{

    constexpr std::uint32_t LUMINANCE_GROUP_SIZE = 16;     //!< postLuminanceCS.hlsl の GROUP_SIZE
    constexpr std::uint32_t LUMINANCE_CELL_SIZE_PX = 4;    //!< postLuminanceCS.hlsl の CELL_SIZE_PX
    constexpr std::uint32_t BLOOM_GROUP_SIZE = 16;         //!< postBrightCS.hlsl の GROUP_SIZE
    constexpr std::uint32_t BLUR_GROUP_SIZE = 64;          //!< postBlurCS.hlsl の GROUP_SIZE

    //!@}
    //============================================================================
    //! @name ブルーム
    //============================================================================
    //!@{

    //! ブルームの画像を、画面の何分の1の大きさで作るか。小さく作ると、同じ半径のぼかしで広くにじみ、速い
    constexpr std::uint32_t BLOOM_DOWNSAMPLE = 4;

    //! 横と縦のぼかしを何回くり返すか。2 回で、にじみが灯りのまわり約 50 ピクセルまで広がる
    constexpr int BLUR_REPEAT_COUNT = 2;

    //!@}

    //! 1フレームの時間の上限（秒）。止まっていたフレームの次に、露出が一気に変わらないようにする
    constexpr float MAX_DELTA_TIME_SEC = 0.1f;

    //! postExposureCS.hlsl の ExposureConstants と同じ並び
    struct ExposureConstants
    {
        float         m_deltaTimeSec = 0.0f;
        std::uint32_t m_groupCount   = 0;
        std::uint32_t m_isFirstFrame = 0;
        float         m_padding      = 0.0f;
    };

    //! postBlurCS.hlsl の BlurConstants と同じ並び
    struct BlurConstants
    {
        std::uint32_t                m_isVertical = 0;
        std::array<std::uint32_t, 3> m_padding    = {};
    };

    //----------------------------------------------------------------------------
    //! shader フォルダーの HLSL のファイルをコンパイルする
    //! @param  [in] fileName shader フォルダーの中のファイル名。例："postBlurCS.hlsl"
    //! @param  [in] target   "cs_5_0" などのシェーダーモデル
    //! @return 失敗したときは nullptr。理由はコンソールに出す
    //----------------------------------------------------------------------------
    Microsoft::WRL::ComPtr<ID3DBlob> CompileShaderFile(const std::wstring& fileName, const char* target)
    {
        const std::wstring path = L"shader/" + fileName;

        Microsoft::WRL::ComPtr<ID3DBlob> code;
        Microsoft::WRL::ComPtr<ID3DBlob> errors;
        const HRESULT result = D3DCompileFromFile(
            path.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", target,
            D3DCOMPILE_ENABLE_STRICTNESS, 0, code.GetAddressOf(), errors.GetAddressOf());
        if (FAILED(result))
        {
            std::wcout << L"PostProcess: " << path << L" をコンパイルできなかった" << std::endl;
            if (errors)
            {
                std::cout << static_cast<const char*>(errors->GetBufferPointer()) << std::endl;
            }
            return nullptr;
        }
        return code;
    }

    //----------------------------------------------------------------------------
    //! シェーダーで読み書きできる 2D の画像を作る
    //! @param  [in] bindFlags D3D11_BIND_SHADER_RESOURCE などの組み合わせ
    //----------------------------------------------------------------------------
    bool CreateTexture(std::uint32_t widthPx, std::uint32_t heightPx, DXGI_FORMAT format, UINT bindFlags, ID3D11Texture2D** texture)
    {
        D3D11_TEXTURE2D_DESC desc = {};
        desc.Width            = widthPx;
        desc.Height           = heightPx;
        desc.MipLevels        = 1;
        desc.ArraySize        = 1;
        desc.Format           = format;
        desc.SampleDesc.Count = 1;
        desc.Usage            = D3D11_USAGE_DEFAULT;
        desc.BindFlags        = bindFlags;
        return SUCCEEDED(Renderer::GetDevice()->CreateTexture2D(&desc, nullptr, texture));
    }

    //----------------------------------------------------------------------------
    //! float2 を elementCount 個並べた、コンピュートシェーダーで読み書きできるバッファーを作る
    //! @detail 中身は全部 0 で始まります。露出の状態は、最初のフレームで測った値にそのまま合わせるため、0 でかまいません。
    //----------------------------------------------------------------------------
    bool CreateFloat2Buffer(std::uint32_t elementCount, ID3D11Buffer** buffer, ID3D11UnorderedAccessView** accessView, ID3D11ShaderResourceView** resourceView)
    {
        constexpr UINT ELEMENT_SIZE = sizeof(float) * 2;

        D3D11_BUFFER_DESC desc   = {};
        desc.ByteWidth           = ELEMENT_SIZE * elementCount;
        desc.Usage               = D3D11_USAGE_DEFAULT;
        desc.BindFlags           = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
        desc.MiscFlags           = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        desc.StructureByteStride = ELEMENT_SIZE;

        const std::vector<float> zeros(static_cast<std::size_t>(elementCount) * 2, 0.0f);
        D3D11_SUBRESOURCE_DATA initialData = {};
        initialData.pSysMem = zeros.data();

        ID3D11Device* device = Renderer::GetDevice();
        if (FAILED(device->CreateBuffer(&desc, &initialData, buffer)))
        {
            return false;
        }

        D3D11_UNORDERED_ACCESS_VIEW_DESC accessDesc = {};
        accessDesc.Format             = DXGI_FORMAT_UNKNOWN;
        accessDesc.ViewDimension      = D3D11_UAV_DIMENSION_BUFFER;
        accessDesc.Buffer.NumElements = elementCount;
        if (FAILED(device->CreateUnorderedAccessView(*buffer, &accessDesc, accessView)))
        {
            return false;
        }

        D3D11_SHADER_RESOURCE_VIEW_DESC resourceDesc = {};
        resourceDesc.Format             = DXGI_FORMAT_UNKNOWN;
        resourceDesc.ViewDimension      = D3D11_SRV_DIMENSION_BUFFER;
        resourceDesc.Buffer.NumElements = elementCount;
        return SUCCEEDED(device->CreateShaderResourceView(*buffer, &resourceDesc, resourceView));
    }

    //----------------------------------------------------------------------------
    //! 16 バイトの定数バッファーを作る。値は UpdateSubresource で毎回書き込む
    //----------------------------------------------------------------------------
    bool CreateConstantBuffer16(ID3D11Buffer** buffer)
    {
        D3D11_BUFFER_DESC desc = {};
        desc.ByteWidth         = 16;
        desc.Usage             = D3D11_USAGE_DEFAULT;
        desc.BindFlags         = D3D11_BIND_CONSTANT_BUFFER;
        return SUCCEEDED(Renderer::GetDevice()->CreateBuffer(&desc, nullptr, buffer));
    }

    //----------------------------------------------------------------------------
    //! コンピュートシェーダーを作る
    //----------------------------------------------------------------------------
    bool CreateComputeShader(const std::wstring& fileName, ID3D11ComputeShader** shader)
    {
        const Microsoft::WRL::ComPtr<ID3DBlob> code = CompileShaderFile(fileName, "cs_5_0");
        if (!code)
        {
            return false;
        }
        return SUCCEEDED(Renderer::GetDevice()->CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, shader));
    }

    //----------------------------------------------------------------------------
    //! 割り算の切り上げ。例：(320, 64) → 5
    //----------------------------------------------------------------------------
    std::uint32_t DivideRoundUp(std::uint32_t value, std::uint32_t divisor)
    {
        return (value + divisor - 1) / divisor;
    }

}    // namespace

bool          PostProcess::m_hasInitFailed        = false;
bool          PostProcess::m_isReady              = false;
bool          PostProcess::m_isFirstFrame         = true;
std::uint32_t PostProcess::m_sceneWidthPx         = 0;
std::uint32_t PostProcess::m_sceneHeightPx        = 0;
std::uint32_t PostProcess::m_bloomWidthPx         = 0;
std::uint32_t PostProcess::m_bloomHeightPx        = 0;
std::uint32_t PostProcess::m_luminanceGroupCountX = 0;
std::uint32_t PostProcess::m_luminanceGroupCountY = 0;

PostProcess::TexturePtr                                     PostProcess::m_sceneTexture;
Microsoft::WRL::ComPtr<ID3D11RenderTargetView>              PostProcess::m_sceneRenderTargetView;
PostProcess::ResourceViewPtr                                PostProcess::m_sceneResourceView;
PostProcess::TexturePtr                                     PostProcess::m_depthTexture;
Microsoft::WRL::ComPtr<ID3D11DepthStencilView>              PostProcess::m_depthStencilView;
PostProcess::ResourceViewPtr                                PostProcess::m_depthResourceView;
Microsoft::WRL::ComPtr<ID3D11RenderTargetView>              PostProcess::m_backBufferRenderTargetView;
PostProcess::BufferPtr                                      PostProcess::m_groupSumBuffer;
PostProcess::AccessViewPtr                                  PostProcess::m_groupSumAccessView;
PostProcess::ResourceViewPtr                                PostProcess::m_groupSumResourceView;
PostProcess::BufferPtr                                      PostProcess::m_exposureBuffer;
PostProcess::AccessViewPtr                                  PostProcess::m_exposureAccessView;
PostProcess::ResourceViewPtr                                PostProcess::m_exposureResourceView;
PostProcess::TexturePtr                                     PostProcess::m_bloomTextures[2];
PostProcess::AccessViewPtr                                  PostProcess::m_bloomAccessViews[2];
PostProcess::ResourceViewPtr                                PostProcess::m_bloomResourceViews[2];
PostProcess::ComputeShaderPtr                               PostProcess::m_luminanceShader;
PostProcess::ComputeShaderPtr                               PostProcess::m_exposureShader;
PostProcess::ComputeShaderPtr                               PostProcess::m_brightShader;
PostProcess::ComputeShaderPtr                               PostProcess::m_blurShader;
Microsoft::WRL::ComPtr<ID3D11VertexShader>                  PostProcess::m_compositeVertexShader;
Microsoft::WRL::ComPtr<ID3D11PixelShader>                   PostProcess::m_compositePixelShader;
PostProcess::BufferPtr                                      PostProcess::m_exposureConstantBuffer;
PostProcess::BufferPtr                                      PostProcess::m_blurConstantBuffer;
Microsoft::WRL::ComPtr<ID3D11SamplerState>                  PostProcess::m_linearClampSampler;

void PostProcess::BeginScene()
{
    if (!m_isReady && !m_hasInitFailed)
    {
        m_isReady       = Init();
        m_hasInitFailed = !m_isReady;
        if (m_hasInitFailed)
        {
            std::cout << "PostProcess: 後処理を作れなかったため、後処理なしで描く" << std::endl;
        }
    }
    if (!m_isReady)
    {
        return;
    }

    ID3D11DeviceContext* context = Renderer::GetDeviceContext();
    context->ClearRenderTargetView(m_sceneRenderTargetView.Get(), SKY_RADIANCE.data());
    context->ClearDepthStencilView(m_depthStencilView.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
    context->OMSetRenderTargets(1, m_sceneRenderTargetView.GetAddressOf(), m_depthStencilView.Get());
}

void PostProcess::EndScene(std::uint64_t deltaTimeMicrosec)
{
    if (!m_isReady)
    {
        return;
    }

    // コンピュートシェーダーで下書きの画面を読むため、描画先から外す
    ID3D11DeviceContext* context = Renderer::GetDeviceContext();
    context->OMSetRenderTargets(0, nullptr, nullptr);

    constexpr float MICROSEC_PER_SEC = 1000000.0f;
    const float deltaTimeSec = std::min(static_cast<float>(deltaTimeMicrosec) / MICROSEC_PER_SEC, MAX_DELTA_TIME_SEC);

    UpdateExposure(deltaTimeSec);
    BuildBloom();
    DrawToBackBuffer();
    m_isFirstFrame = false;
}

bool PostProcess::Init()
{
    ID3D11Device* device = Renderer::GetDevice();

    m_sceneWidthPx  = Application::GetWidth();
    m_sceneHeightPx = Application::GetHeight();
    m_bloomWidthPx  = std::max(m_sceneWidthPx / BLOOM_DOWNSAMPLE, 1u);
    m_bloomHeightPx = std::max(m_sceneHeightPx / BLOOM_DOWNSAMPLE, 1u);
    m_luminanceGroupCountX = DivideRoundUp(m_sceneWidthPx / LUMINANCE_CELL_SIZE_PX, LUMINANCE_GROUP_SIZE);
    m_luminanceGroupCountY = DivideRoundUp(m_sceneHeightPx / LUMINANCE_CELL_SIZE_PX, LUMINANCE_GROUP_SIZE);

    // 下書きの画面
    if (!CreateTexture(m_sceneWidthPx, m_sceneHeightPx, SCENE_FORMAT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, m_sceneTexture.GetAddressOf())
        || FAILED(device->CreateRenderTargetView(m_sceneTexture.Get(), nullptr, m_sceneRenderTargetView.GetAddressOf()))
        || FAILED(device->CreateShaderResourceView(m_sceneTexture.Get(), nullptr, m_sceneResourceView.GetAddressOf())))
    {
        return false;
    }

    // 奥行き。書き込むときは D32_FLOAT、読むときは R32_FLOAT として見るため、形式を決めない R32_TYPELESS で作る
    if (!CreateTexture(m_sceneWidthPx, m_sceneHeightPx, DXGI_FORMAT_R32_TYPELESS, D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE, m_depthTexture.GetAddressOf()))
    {
        return false;
    }
    D3D11_DEPTH_STENCIL_VIEW_DESC depthDesc = {};
    depthDesc.Format        = DXGI_FORMAT_D32_FLOAT;
    depthDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    D3D11_SHADER_RESOURCE_VIEW_DESC depthResourceDesc = {};
    depthResourceDesc.Format              = DXGI_FORMAT_R32_FLOAT;
    depthResourceDesc.ViewDimension       = D3D11_SRV_DIMENSION_TEXTURE2D;
    depthResourceDesc.Texture2D.MipLevels = 1;
    if (FAILED(device->CreateDepthStencilView(m_depthTexture.Get(), &depthDesc, m_depthStencilView.GetAddressOf()))
        || FAILED(device->CreateShaderResourceView(m_depthTexture.Get(), &depthResourceDesc, m_depthResourceView.GetAddressOf())))
    {
        return false;
    }

    // 最後に描く画面。Renderer の描画先は private のため、同じバックバッファーから自分の描画先を作る
    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
    if (FAILED(Renderer::GetSwapChain()->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf())))
        || FAILED(device->CreateRenderTargetView(backBuffer.Get(), nullptr, m_backBufferRenderTargetView.GetAddressOf())))
    {
        return false;
    }

    // 明るさの合計と露出の状態
    const std::uint32_t groupCount = m_luminanceGroupCountX * m_luminanceGroupCountY;
    if (!CreateFloat2Buffer(groupCount, m_groupSumBuffer.GetAddressOf(), m_groupSumAccessView.GetAddressOf(), m_groupSumResourceView.GetAddressOf())
        || !CreateFloat2Buffer(1, m_exposureBuffer.GetAddressOf(), m_exposureAccessView.GetAddressOf(), m_exposureResourceView.GetAddressOf()))
    {
        return false;
    }

    // ブルームの画像 2 枚
    for (int i = 0; i < 2; ++i)
    {
        if (!CreateTexture(m_bloomWidthPx, m_bloomHeightPx, SCENE_FORMAT, D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE, m_bloomTextures[i].GetAddressOf())
            || FAILED(device->CreateUnorderedAccessView(m_bloomTextures[i].Get(), nullptr, m_bloomAccessViews[i].GetAddressOf()))
            || FAILED(device->CreateShaderResourceView(m_bloomTextures[i].Get(), nullptr, m_bloomResourceViews[i].GetAddressOf())))
        {
            return false;
        }
    }

    // シェーダー
    if (!CreateComputeShader(L"postLuminanceCS.hlsl", m_luminanceShader.GetAddressOf())
        || !CreateComputeShader(L"postExposureCS.hlsl", m_exposureShader.GetAddressOf())
        || !CreateComputeShader(L"postBrightCS.hlsl", m_brightShader.GetAddressOf())
        || !CreateComputeShader(L"postBlurCS.hlsl", m_blurShader.GetAddressOf()))
    {
        return false;
    }
    const Microsoft::WRL::ComPtr<ID3DBlob> vertexCode = CompileShaderFile(L"postCompositeVS.hlsl", "vs_5_0");
    const Microsoft::WRL::ComPtr<ID3DBlob> pixelCode  = CompileShaderFile(L"postCompositePS.hlsl", "ps_5_0");
    if (!vertexCode || !pixelCode
        || FAILED(device->CreateVertexShader(vertexCode->GetBufferPointer(), vertexCode->GetBufferSize(), nullptr, m_compositeVertexShader.GetAddressOf()))
        || FAILED(device->CreatePixelShader(pixelCode->GetBufferPointer(), pixelCode->GetBufferSize(), nullptr, m_compositePixelShader.GetAddressOf())))
    {
        return false;
    }

    // 定数バッファーとサンプラー
    D3D11_SAMPLER_DESC samplerDesc = {};
    samplerDesc.Filter         = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    samplerDesc.AddressU       = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressV       = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.AddressW       = D3D11_TEXTURE_ADDRESS_CLAMP;
    samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    samplerDesc.MaxLOD         = D3D11_FLOAT32_MAX;
    return CreateConstantBuffer16(m_exposureConstantBuffer.GetAddressOf())
        && CreateConstantBuffer16(m_blurConstantBuffer.GetAddressOf())
        && SUCCEEDED(device->CreateSamplerState(&samplerDesc, m_linearClampSampler.GetAddressOf()));
}

void PostProcess::UpdateExposure(float deltaTimeSec)
{
    ID3D11DeviceContext* context = Renderer::GetDeviceContext();
    ID3D11UnorderedAccessView* const noAccessView   = nullptr;
    ID3D11ShaderResourceView* const  noResourceView = nullptr;

    // グループごとに明るさを合計する
    context->CSSetShader(m_luminanceShader.Get(), nullptr, 0);
    context->CSSetShaderResources(0, 1, m_sceneResourceView.GetAddressOf());
    context->CSSetSamplers(0, 1, m_linearClampSampler.GetAddressOf());
    context->CSSetUnorderedAccessViews(0, 1, m_groupSumAccessView.GetAddressOf(), nullptr);
    context->Dispatch(m_luminanceGroupCountX, m_luminanceGroupCountY, 1);
    context->CSSetUnorderedAccessViews(0, 1, &noAccessView, nullptr);
    context->CSSetShaderResources(0, 1, &noResourceView);

    // 合計を1つにまとめて、露出を決める
    const ExposureConstants constants =
    {
        .m_deltaTimeSec = deltaTimeSec,
        .m_groupCount   = m_luminanceGroupCountX * m_luminanceGroupCountY,
        .m_isFirstFrame = m_isFirstFrame ? 1u : 0u,
    };
    context->UpdateSubresource(m_exposureConstantBuffer.Get(), 0, nullptr, &constants, 0, 0);
    context->CSSetShader(m_exposureShader.Get(), nullptr, 0);
    context->CSSetConstantBuffers(0, 1, m_exposureConstantBuffer.GetAddressOf());
    context->CSSetShaderResources(0, 1, m_groupSumResourceView.GetAddressOf());
    context->CSSetUnorderedAccessViews(0, 1, m_exposureAccessView.GetAddressOf(), nullptr);
    context->Dispatch(1, 1, 1);
    context->CSSetUnorderedAccessViews(0, 1, &noAccessView, nullptr);
    context->CSSetShaderResources(0, 1, &noResourceView);
}

void PostProcess::BuildBloom()
{
    ID3D11DeviceContext* context = Renderer::GetDeviceContext();
    ID3D11UnorderedAccessView* const noAccessView      = nullptr;
    ID3D11ShaderResourceView* const  noResourceViews[2] = { nullptr, nullptr };

    // 明るい所だけを、1/4 の大きさで m_bloomTextures[0] に取り出す
    ID3D11ShaderResourceView* const brightInputs[2] = { m_sceneResourceView.Get(), m_exposureResourceView.Get() };
    context->CSSetShader(m_brightShader.Get(), nullptr, 0);
    context->CSSetShaderResources(0, 2, brightInputs);
    context->CSSetSamplers(0, 1, m_linearClampSampler.GetAddressOf());
    context->CSSetUnorderedAccessViews(0, 1, m_bloomAccessViews[0].GetAddressOf(), nullptr);
    context->Dispatch(DivideRoundUp(m_bloomWidthPx, BLOOM_GROUP_SIZE), DivideRoundUp(m_bloomHeightPx, BLOOM_GROUP_SIZE), 1);
    context->CSSetUnorderedAccessViews(0, 1, &noAccessView, nullptr);
    context->CSSetShaderResources(0, 2, noResourceViews);

    // 横（0 → 1）と縦（1 → 0）をくり返す。最後は m_bloomTextures[0] に戻る
    context->CSSetShader(m_blurShader.Get(), nullptr, 0);
    context->CSSetConstantBuffers(0, 1, m_blurConstantBuffer.GetAddressOf());
    for (int repeat = 0; repeat < BLUR_REPEAT_COUNT; ++repeat)
    {
        for (int pass = 0; pass < 2; ++pass)
        {
            const bool isVertical = (pass == 1);
            const int  source     = isVertical ? 1 : 0;
            const int  output     = isVertical ? 0 : 1;

            const BlurConstants constants = { .m_isVertical = isVertical ? 1u : 0u };
            context->UpdateSubresource(m_blurConstantBuffer.Get(), 0, nullptr, &constants, 0, 0);
            context->CSSetShaderResources(0, 1, m_bloomResourceViews[source].GetAddressOf());
            context->CSSetUnorderedAccessViews(0, 1, m_bloomAccessViews[output].GetAddressOf(), nullptr);

            // 1つのグループが、1 行（か 1 列）の 64 ピクセルを受け持つ
            const std::uint32_t lineLength = isVertical ? m_bloomHeightPx : m_bloomWidthPx;
            const std::uint32_t lineCount  = isVertical ? m_bloomWidthPx : m_bloomHeightPx;
            context->Dispatch(DivideRoundUp(lineLength, BLUR_GROUP_SIZE), lineCount, 1);

            context->CSSetUnorderedAccessViews(0, 1, &noAccessView, nullptr);
            context->CSSetShaderResources(0, 1, noResourceViews);
        }
    }
}

void PostProcess::DrawToBackBuffer()
{
    ID3D11DeviceContext* context = Renderer::GetDeviceContext();

    // 3D のゲームオブジェクトは、初期化のときに設定されたブレンドの設定を前提に描くため、描き終えたら元に戻す
    Microsoft::WRL::ComPtr<ID3D11BlendState> previousBlendState;
    std::array<float, 4> previousBlendFactor = {};
    UINT previousSampleMask = 0;
    context->OMGetBlendState(previousBlendState.GetAddressOf(), previousBlendFactor.data(), &previousSampleMask);

    context->OMSetRenderTargets(1, m_backBufferRenderTargetView.GetAddressOf(), nullptr);
    context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);

    // 頂点バッファーを使わずに、頂点の番号だけで三角形を作る。線を描くときのジオメトリシェーダーが残っていると形が変わるため外す
    context->IASetInputLayout(nullptr);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(m_compositeVertexShader.Get(), nullptr, 0);
    context->GSSetShader(nullptr, nullptr, 0);
    context->PSSetShader(m_compositePixelShader.Get(), nullptr, 0);

    ID3D11ShaderResourceView* const inputs[4] =
    {
        m_sceneResourceView.Get(),
        m_depthResourceView.Get(),
        m_bloomResourceViews[0].Get(),
        m_exposureResourceView.Get(),
    };
    context->PSSetShaderResources(0, 4, inputs);
    context->PSSetSamplers(1, 1, m_linearClampSampler.GetAddressOf());
    context->Draw(3, 0);

    // 次のフレームで下書きの画面と奥行きを描画先にするため、読む側から外す
    ID3D11ShaderResourceView* const noResourceViews[4] = { nullptr, nullptr, nullptr, nullptr };
    context->PSSetShaderResources(0, 4, noResourceViews);
    context->OMSetBlendState(previousBlendState.Get(), previousBlendFactor.data(), previousSampleMask);
}
