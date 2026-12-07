//----------------------------------------------------------------------------
//! @file  Stage.cpp
//! @brief プレイヤーと敵が動き回るステージ Stage の実装
//----------------------------------------------------------------------------
#include "Stage.h"

#include <iostream>    // std::cout

#include "../../system/CGmdlMesh.h"            // モデルファイルの読み込み
#include "../../system/CGmdlMeshRenderer.h"    // m_renderer の作成と破棄に完全な型が必要
#include "../../system/CShader.h"              // ShaderManager に登録するシェーダーの型
#include "../../system/meshmanager.h"          // ShaderManager
#include "../../system/renderer.h"             // Renderer::SetWorldMatrix

namespace
{
    //============================================================================
    //! @name 見た目の素材
    //============================================================================
    //!@{

    //! 実行ファイルの作業フォルダからの相対パス。テクスチャはこのファイルの中に入っている
    constexpr const char* MODEL_PATH = "assets/model/stage/stagePBR.gmdl";

    //! ShaderManager に登録する名前。同じシェーダーを使うほかのゲームオブジェクトと名前をそろえる
    constexpr const char* SHADER_KEY = "Pbr";

    //!@}

}    // namespace

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
Stage::Stage(SceneBase* owningScene)
    : GameObject(owningScene)
{
}

//----------------------------------------------------------------------------
//! m_renderer の破棄。CGmdlMeshRenderer の完全な型が必要なため、定義は Stage.cpp に置く
//----------------------------------------------------------------------------
Stage::~Stage() = default;

//----------------------------------------------------------------------------
//! シーンに入ったときの準備
//----------------------------------------------------------------------------
void Stage::Init()
{
    // ほかのゲームオブジェクトと同じシェーダーを使うため、先に登録されている場合は作り直さない
    if (!ShaderManager::Contains(SHADER_KEY))
    {
        std::unique_ptr<CShader> shader = std::make_unique<CShader>();
        shader->Create("shader/pbrVS.hlsl", "shader/pbrPS.hlsl");
        ShaderManager::Register<CShader>(SHADER_KEY, std::move(shader));
    }

    // 読み込みに失敗した場合はモデルを描かずにゲームを続け、原因をコンソールに残す
    CGmdlMesh mesh{};
    if (!mesh.Load(MODEL_PATH))
    {
        std::cout << "Stage: " << MODEL_PATH << " を読み込めなかった: " << mesh.GetLastError() << std::endl;
        return;
    }

    // 頂点・インデックス・テクスチャは CGmdlMeshRenderer::Init で m_renderer 側へ移されるため、mesh は Init を抜けたときに破棄してよい
    m_renderer = std::make_unique<CGmdlMeshRenderer>();
    m_renderer->Init(mesh);
}

//----------------------------------------------------------------------------
//! 1フレームぶんの状態の更新
//----------------------------------------------------------------------------
void Stage::Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    // ステージは動かないため、更新するものはない
}

//----------------------------------------------------------------------------
//! ステージの描画
//----------------------------------------------------------------------------
void Stage::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    if (m_renderer == nullptr)
    {
        return;
    }

    ShaderManager::Get<CShader>(SHADER_KEY)->SetGPU();

    // Renderer::SetWorldMatrix の引数が const ではないポインターのため、m_srt.GetMatrix の結果をいったんローカル変数に置く
    Matrix4x4 world = m_srt.GetMatrix();
    Renderer::SetWorldMatrix(&world);

    m_renderer->DrawPbr();
}

//----------------------------------------------------------------------------
//! シーンから消えるときの後片付け
//----------------------------------------------------------------------------
void Stage::Dispose()
{
    // m_renderer はデストラクターで破棄されるため、ここで解放するものはない
}
