//----------------------------------------------------------------------------
//! @file  PostProcess.h
//! @brief 3D の描画に自動露出・ブルーム・星空・トーンマップを掛ける PostProcess の宣言
//----------------------------------------------------------------------------
#pragma once

#include <cstdint>

#include <d3d11.h>                 // 値メンバーの型 ID3D11Texture2D など
#include <wrl/client.h>            // 値メンバーの型 Microsoft::WRL::ComPtr

//============================================================================
//! 3D の描画を下書きの画面に描かせ、最後に画面全体を仕上げて、画面（バックバッファー）に描く
//! @detail 流れは「明るさを測る → 露出を決める → 明るい所をぼかす → 星空・露出・ブルームを足してトーンマップ」です。
//!         明るさを測る・露出を決める・ぼかすの3つは、コンピュートシェーダーで行います。
//!         SceneBase::Draw が、ゲームオブジェクトを描く前に BeginScene を、描いた後に EndScene を呼びます。
//!         EndScene の後に描く物（Direct2D の文字や ImGui）は、後処理を通らずに画面へ直接描かれます。
//!         Renderer と同じく、ゲームの中で1つだけあればよいため、static の関数だけで使います。
//============================================================================
class PostProcess
{
public:
    //  3D の描画先を下書きの画面に切り替え、夜空の色で塗りつぶす
    //  初めて呼ばれたときに、画面とシェーダーを作る。作れなかったときは何もせず、3D は画面へ直接描かれる
    static void BeginScene();

    //  下書きの画面を仕上げて画面に描き、描画先を画面に戻す
    //! @param [in] deltaTimeMicrosec 前のフレームからの時間。露出を少しずつ変える速さに使う
    static void EndScene(std::uint64_t deltaTimeMicrosec);

private:
    //  画面の大きさの下書き・奥行き・ブルームの画像と、シェーダーを作る
    //! @return 全部作れたときは true
    static bool Init();

    //  下書きの画面の明るさを測り、露出の状態を更新する
    static void UpdateExposure(float deltaTimeSec);

    //  明るい所を取り出してぼかし、m_bloomTextures[0] に置く
    static void BuildBloom();

    //  下書き・ブルーム・露出をまとめて、画面に描く
    static void DrawToBackBuffer();

    using ComputeShaderPtr = Microsoft::WRL::ComPtr<ID3D11ComputeShader>;
    using TexturePtr       = Microsoft::WRL::ComPtr<ID3D11Texture2D>;
    using BufferPtr        = Microsoft::WRL::ComPtr<ID3D11Buffer>;
    using ResourceViewPtr  = Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>;
    using AccessViewPtr    = Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView>;

    //! Init が1度でも失敗したら true。毎フレーム作り直そうとして、同じエラーを出し続けないため
    static bool m_hasInitFailed;

    //! Init が成功したら true
    static bool m_isReady;

    //! 最初のフレームは、露出を少しずつ変えずに、測った明るさにそのまま合わせる
    static bool m_isFirstFrame;

    static std::uint32_t m_sceneWidthPx;
    static std::uint32_t m_sceneHeightPx;
    static std::uint32_t m_bloomWidthPx;
    static std::uint32_t m_bloomHeightPx;

    //! postLuminanceCS.hlsl を動かす、横と縦のグループの数
    static std::uint32_t m_luminanceGroupCountX;
    static std::uint32_t m_luminanceGroupCountY;

    //! 3D を描く、明るさの範囲の広い下書きの画面（16 ビットの小数）
    static TexturePtr                                     m_sceneTexture;
    static Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_sceneRenderTargetView;
    static ResourceViewPtr                                m_sceneResourceView;

    //! 下書きの画面の奥行き。夜空の場所を見分けるため、シェーダーで読めるように作る
    static TexturePtr                                     m_depthTexture;
    static Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_depthStencilView;
    static ResourceViewPtr                                m_depthResourceView;

    //! 最後に描く画面（スワップチェーンのバックバッファー）
    static Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_backBufferRenderTargetView;

    //! postLuminanceCS.hlsl が書く、グループごとの明るさの合計
    static BufferPtr       m_groupSumBuffer;
    static AccessViewPtr   m_groupSumAccessView;
    static ResourceViewPtr m_groupSumResourceView;

    //! 露出の状態。フレームをまたいで残る。[x]: 今の露出（log2）  [y]: 画面の平均の明るさ（log2）
    static BufferPtr       m_exposureBuffer;
    static AccessViewPtr   m_exposureAccessView;
    static ResourceViewPtr m_exposureResourceView;

    //! ブルームの画像（1/4 の大きさ）。横と縦のぼかしで、交互に読み書きする2枚
    static TexturePtr      m_bloomTextures[2];
    static AccessViewPtr   m_bloomAccessViews[2];
    static ResourceViewPtr m_bloomResourceViews[2];

    static ComputeShaderPtr m_luminanceShader;
    static ComputeShaderPtr m_exposureShader;
    static ComputeShaderPtr m_brightShader;
    static ComputeShaderPtr m_blurShader;
    static Microsoft::WRL::ComPtr<ID3D11VertexShader> m_compositeVertexShader;
    static Microsoft::WRL::ComPtr<ID3D11PixelShader>  m_compositePixelShader;

    static BufferPtr m_exposureConstantBuffer;
    static BufferPtr m_blurConstantBuffer;
    static Microsoft::WRL::ComPtr<ID3D11SamplerState> m_linearClampSampler;
};
