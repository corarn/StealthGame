//----------------------------------------------------------------------------
//! @file  PostProcess.cpp
//! @brief 3D の描画に自動露出・ブルーム・星空・トーンマップを掛ける PostProcess の実装
//----------------------------------------------------------------------------
#include "PostProcess.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <d3dcompiler.h>

#include "../Application.h"
#include "imgui/imgui.h"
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

    //============================================================================
    //! @name 天の川
    //============================================================================
    //!@{

    //! 天の川の地図の大きさ。1 テクセルが約 0.09 度で、画面の 1 ピクセル（約 0.05 度）の約 2 倍
    //! 授業は 8192 x 4096（256MB）だが、メモリを 1/4 にするため半分にした。塵の細い筋は少しぼやける
    constexpr std::uint32_t MILKY_WAY_WIDTH_TEXELS  = 4096;
    constexpr std::uint32_t MILKY_WAY_HEIGHT_TEXELS = 2048;
    constexpr std::uint32_t MILKY_WAY_GROUP_SIZE    = 8;    //!< postMilkyWayCS.hlsl の GROUP_SIZE

    //! 空を見る人の緯度（ラジアン、北緯 35 度）。授業の celestial.h の SkyRotation::Settings と同じ値
    constexpr float OBSERVER_LATITUDE_RAD = 0.6109f;

    //! 星の表の向きから銀河座標への回転（行優先）。授業の celestial.cpp の MakeCatalogueToGalacticMatrix と同じ値
    constexpr std::array<std::array<float, 3>, 3> CATALOGUE_TO_GALACTIC =
    { {
        { -0.8734370902f, -0.4838350155f, -0.0548755604f },
        { -0.4448296300f,  0.7469822445f,  0.4941094279f },
        { -0.1980763734f,  0.4559837762f, -0.8676661490f },
    } };

    //!@}
    //============================================================================
    //! @name F1 の窓のつまみ
    //============================================================================
    //!@{

    constexpr float MIN_EXPOSURE_COMPENSATION_EV = -3.0f;
    constexpr float MAX_EXPOSURE_COMPENSATION_EV = 3.0f;
    constexpr float MAX_BLOOM_STRENGTH           = 2.0f;
    constexpr float MAX_MILKY_WAY_STRENGTH       = 8.0f;
    constexpr float MAX_SKY_ROTATION_DEG         = 360.0f;

    //! 窓を初めて出す位置（画面の左上からのピクセル）。左上の「Debug Information」の窓と重ならない、画面の右上にする
    constexpr float DEBUG_WINDOW_X_PX = 900.0f;
    constexpr float DEBUG_WINDOW_Y_PX = 20.0f;

    //!@}

    //! 起動したときのつまみの値
    //! ブルームは手本（MissionScene.cpp の --bloom の既定値）と同じ 0.32
    //! 天の川は、地図そのまま（1.0）では夜空が暗くて帯が見えないため、濃くした
    //! 空の回転は、タイトルとスタート地点のカメラから、天の川が空を斜めに渡って見える角度にした
    constexpr float DEFAULT_EXPOSURE_COMPENSATION_EV = 0.0f;
    constexpr float DEFAULT_BLOOM_STRENGTH           = 0.32f;
    constexpr float DEFAULT_MILKY_WAY_STRENGTH       = 3.0f;
    constexpr float DEFAULT_SKY_ROTATION_DEG         = 225.0f;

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

    //! postCompositePS.hlsl の CompositeConstants と同じ並び
    struct CompositeConstants
    {
        std::array<std::array<float, 4>, 3> m_worldToGalacticRows = {};
        float m_exposureCompensationEv = 0.0f;
        float m_bloomStrength          = 0.0f;
        float m_milkyWayStrength       = 0.0f;
        float m_padding                = 0.0f;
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
    //! 定数バッファーを作る。値は UpdateSubresource で毎回書き込む
    //! @param  [in] byteWidth 16 の倍数の大きさ
    //----------------------------------------------------------------------------
    bool CreateConstantBuffer(UINT byteWidth, ID3D11Buffer** buffer)
    {
        D3D11_BUFFER_DESC desc = {};
        desc.ByteWidth         = byteWidth;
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

    using Matrix3 = std::array<std::array<float, 3>, 3>;

    //----------------------------------------------------------------------------
    //! 単位ベクトルの軸のまわりに回す行列（ロドリゲスの回転公式）。授業の celestial.cpp の MakeRotationAboutAxis と同じ式
    //----------------------------------------------------------------------------
    Matrix3 MakeRotationAboutAxis(const std::array<float, 3>& axis, float angleRad)
    {
        const float sine           = std::sin(angleRad);
        const float cosine         = std::cos(angleRad);
        const float oneMinusCosine = 1.0f - cosine;
        const float x = axis[0];
        const float y = axis[1];
        const float z = axis[2];
        return
        { {
            { oneMinusCosine * x * x + cosine,     oneMinusCosine * x * y - sine * z, oneMinusCosine * x * z + sine * y },
            { oneMinusCosine * x * y + sine * z, oneMinusCosine * y * y + cosine,     oneMinusCosine * y * z - sine * x },
            { oneMinusCosine * x * z - sine * y, oneMinusCosine * y * z + sine * x, oneMinusCosine * z * z + cosine     },
        } };
    }

    //----------------------------------------------------------------------------
    //! 行列の積（left x right）
    //----------------------------------------------------------------------------
    Matrix3 Multiply(const Matrix3& left, const Matrix3& right)
    {
        Matrix3 result = {};
        for (int row = 0; row < 3; ++row)
        {
            for (int column = 0; column < 3; ++column)
            {
                for (int k = 0; k < 3; ++k)
                {
                    result[row][column] += left[row][k] * right[k][column];
                }
            }
        }
        return result;
    }

    //----------------------------------------------------------------------------
    //! 転置。回転の行列では、逆の回転になる
    //----------------------------------------------------------------------------
    Matrix3 Transpose(const Matrix3& matrix)
    {
        Matrix3 result = {};
        for (int row = 0; row < 3; ++row)
        {
            for (int column = 0; column < 3; ++column)
            {
                result[row][column] = matrix[column][row];
            }
        }
        return result;
    }

    //----------------------------------------------------------------------------
    //! ワールドの向きを銀河座標へ回す行列
    //! @detail 授業の SkyRotation::skyMatrix と同じく、星の表を北緯 35 度の空へ傾けてから、天の極のまわりに回します。
    //!         その逆（転置）でワールドを星の表の向きへ戻し、星の表の向きから銀河座標へ回します。
    //----------------------------------------------------------------------------
    Matrix3 MakeWorldToGalacticMatrix(float skyRotationDeg)
    {
        constexpr float PI             = 3.14159265f;
        constexpr float DEG_TO_RAD     = PI / 180.0f;
        constexpr float HALF_PI        = PI * 0.5f;
        const Matrix3 tiltToLatitude   = MakeRotationAboutAxis({ 1.0f, 0.0f, 0.0f }, OBSERVER_LATITUDE_RAD - HALF_PI);
        const std::array<float, 3> awayFromPole = { 0.0f, -std::sin(OBSERVER_LATITUDE_RAD), std::cos(OBSERVER_LATITUDE_RAD) };
        const Matrix3 dailyRotation    = MakeRotationAboutAxis(awayFromPole, skyRotationDeg * DEG_TO_RAD);
        const Matrix3 catalogueToWorld = Multiply(dailyRotation, tiltToLatitude);
        return Multiply(CATALOGUE_TO_GALACTIC, Transpose(catalogueToWorld));
    }

    //----------------------------------------------------------------------------
    //! 割り算の切り上げ。例：(320, 64) → 5
    //----------------------------------------------------------------------------
    std::uint32_t DivideRoundUp(std::uint32_t value, std::uint32_t divisor)
    {
        return (value + divisor - 1) / divisor;
    }

}    // namespace

PostProcess::Settings PostProcess::m_settings =
{
    .m_exposureCompensationEv = DEFAULT_EXPOSURE_COMPENSATION_EV,
    .m_bloomStrength          = DEFAULT_BLOOM_STRENGTH,
    .m_milkyWayStrength       = DEFAULT_MILKY_WAY_STRENGTH,
    .m_skyRotationDeg         = DEFAULT_SKY_ROTATION_DEG,
};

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
PostProcess::TexturePtr                                     PostProcess::m_milkyWayTexture;
PostProcess::ResourceViewPtr                                PostProcess::m_milkyWayResourceView;
PostProcess::BufferPtr                                      PostProcess::m_blurConstantBuffer;
PostProcess::BufferPtr                                      PostProcess::m_compositeConstantBuffer;
Microsoft::WRL::ComPtr<ID3D11SamplerState>                  PostProcess::m_linearClampSampler;
Microsoft::WRL::ComPtr<ID3D11SamplerState>                  PostProcess::m_linearWrapSampler;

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
    if (!CreateConstantBuffer(sizeof(ExposureConstants), m_exposureConstantBuffer.GetAddressOf())
        || !CreateConstantBuffer(sizeof(BlurConstants), m_blurConstantBuffer.GetAddressOf())
        || !CreateConstantBuffer(sizeof(CompositeConstants), m_compositeConstantBuffer.GetAddressOf())
        || FAILED(device->CreateSamplerState(&samplerDesc, m_linearClampSampler.GetAddressOf())))
    {
        return false;
    }
    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
    if (FAILED(device->CreateSamplerState(&samplerDesc, m_linearWrapSampler.GetAddressOf())))
    {
        return false;
    }

    return BakeMilkyWay();
}

bool PostProcess::BakeMilkyWay()
{
    ID3D11Device* device = Renderer::GetDevice();
    Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView> milkyWayAccessView;
    ComputeShaderPtr                                  milkyWayShader;
    if (!CreateTexture(MILKY_WAY_WIDTH_TEXELS, MILKY_WAY_HEIGHT_TEXELS, SCENE_FORMAT, D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE, m_milkyWayTexture.GetAddressOf())
        || FAILED(device->CreateUnorderedAccessView(m_milkyWayTexture.Get(), nullptr, milkyWayAccessView.GetAddressOf()))
        || FAILED(device->CreateShaderResourceView(m_milkyWayTexture.Get(), nullptr, m_milkyWayResourceView.GetAddressOf()))
        || !CreateComputeShader(L"postMilkyWayCS.hlsl", milkyWayShader.GetAddressOf()))
    {
        return false;
    }

    // 天の川の形は変わらないため、起動時に1回だけ計算して、シェーダーと書き込み口は捨てる
    ID3D11DeviceContext* context = Renderer::GetDeviceContext();
    ID3D11UnorderedAccessView* const noAccessView = nullptr;
    context->CSSetShader(milkyWayShader.Get(), nullptr, 0);
    context->CSSetUnorderedAccessViews(0, 1, milkyWayAccessView.GetAddressOf(), nullptr);
    context->Dispatch(DivideRoundUp(MILKY_WAY_WIDTH_TEXELS, MILKY_WAY_GROUP_SIZE), DivideRoundUp(MILKY_WAY_HEIGHT_TEXELS, MILKY_WAY_GROUP_SIZE), 1);
    context->CSSetUnorderedAccessViews(0, 1, &noAccessView, nullptr);
    return true;
}

void PostProcess::DrawDebugUI()
{
    // 2回目からは、遊ぶ人が動かした位置（imgui.ini に残る）を使う
    ImGui::SetNextWindowPos(ImVec2(DEBUG_WINDOW_X_PX, DEBUG_WINDOW_Y_PX), ImGuiCond_FirstUseEver);
    ImGui::Begin("画面の仕上げ");
    ImGui::SliderFloat("明るさの補正（EV）", &m_settings.m_exposureCompensationEv, MIN_EXPOSURE_COMPENSATION_EV, MAX_EXPOSURE_COMPENSATION_EV, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("ブルームの強さ", &m_settings.m_bloomStrength, 0.0f, MAX_BLOOM_STRENGTH, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("天の川の濃さ", &m_settings.m_milkyWayStrength, 0.0f, MAX_MILKY_WAY_STRENGTH, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("空の回転（度）", &m_settings.m_skyRotationDeg, 0.0f, MAX_SKY_ROTATION_DEG, "%.0f", ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::Button("初めの値に戻す"))
    {
        m_settings.m_exposureCompensationEv = DEFAULT_EXPOSURE_COMPENSATION_EV;
        m_settings.m_bloomStrength          = DEFAULT_BLOOM_STRENGTH;
        m_settings.m_milkyWayStrength       = DEFAULT_MILKY_WAY_STRENGTH;
        m_settings.m_skyRotationDeg         = DEFAULT_SKY_ROTATION_DEG;
    }
    ImGui::End();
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

    const Matrix3 worldToGalactic = MakeWorldToGalacticMatrix(m_settings.m_skyRotationDeg);
    CompositeConstants constants =
    {
        .m_exposureCompensationEv = m_settings.m_exposureCompensationEv,
        .m_bloomStrength          = m_settings.m_bloomStrength,
        .m_milkyWayStrength       = m_settings.m_milkyWayStrength,
    };
    for (int row = 0; row < 3; ++row)
    {
        constants.m_worldToGalacticRows[row] = { worldToGalactic[row][0], worldToGalactic[row][1], worldToGalactic[row][2], 0.0f };
    }
    context->UpdateSubresource(m_compositeConstantBuffer.Get(), 0, nullptr, &constants, 0, 0);

    // b10 は 3D の描画で使っていない番号のため、ほかの定数バッファーを上書きしない
    constexpr UINT COMPOSITE_CONSTANT_SLOT = 10;
    context->PSSetConstantBuffers(COMPOSITE_CONSTANT_SLOT, 1, m_compositeConstantBuffer.GetAddressOf());

    ID3D11ShaderResourceView* const inputs[5] =
    {
        m_sceneResourceView.Get(),
        m_depthResourceView.Get(),
        m_bloomResourceViews[0].Get(),
        m_exposureResourceView.Get(),
        m_milkyWayResourceView.Get(),
    };
    context->PSSetShaderResources(0, 5, inputs);
    context->PSSetSamplers(1, 1, m_linearClampSampler.GetAddressOf());
    context->PSSetSamplers(2, 1, m_linearWrapSampler.GetAddressOf());
    context->Draw(3, 0);

    // 次のフレームで下書きの画面と奥行きを描画先にするため、読む側から外す
    ID3D11ShaderResourceView* const noResourceViews[5] = { nullptr, nullptr, nullptr, nullptr, nullptr };
    context->PSSetShaderResources(0, 5, noResourceViews);
    context->OMSetBlendState(previousBlendState.Get(), previousBlendFactor.data(), previousSampleMask);
}
