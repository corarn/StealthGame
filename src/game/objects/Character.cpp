//----------------------------------------------------------------------------
//! @file  Character.cpp
//! @brief プレイヤーと敵の共通の親 Character の実装
//----------------------------------------------------------------------------
#include "Character.h"

#include <cfloat>
#include <cmath>
#include <iostream>

#include "../../system/CGmdlMesh.h"
#include "../../system/CGmdlMeshRenderer.h"
#include "../../system/CShader.h"
#include "../../system/meshmanager.h"
#include "../../system/renderer.h"

namespace
{
    //============================================================================
    //! @name 見た目の素材
    //============================================================================
    //!@{

    //! ShaderManager に登録する名前。ほかのゲームオブジェクトの描画でも同じシェーダーを使うため、名前をそろえる
    constexpr const char* SHADER_KEY = "Pbr";

    //!@}

}    // namespace

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
Character::Character(SceneBase* owningScene)
    : GameObject(owningScene)
{
}

//----------------------------------------------------------------------------
//! m_renderer の破棄。CGmdlMeshRenderer の完全な型が必要なため、定義は Character.cpp に置く
//----------------------------------------------------------------------------
Character::~Character() = default;

//----------------------------------------------------------------------------
//! LoadModel で読み込んだモデルの描画
//----------------------------------------------------------------------------
void Character::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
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
//! Draw で描くモデルの読み込み
//----------------------------------------------------------------------------
void Character::LoadModel(const char* modelPath)
{
    // ほかのゲームオブジェクトと同じシェーダーを使うため、先に登録されている場合は作り直さない
    if (!ShaderManager::Contains(SHADER_KEY))
    {
        std::unique_ptr<CShader> shader = std::make_unique<CShader>();
        shader->Create("shader/pbrVS.hlsl", "shader/pbrPS.hlsl");
        ShaderManager::Register<CShader>(SHADER_KEY, std::move(shader));
    }

    CGmdlMesh mesh{};
    if (!mesh.Load(modelPath))
    {
        std::cout << "Character::LoadModel: " << modelPath << " を読み込めなかった: " << mesh.GetLastError() << std::endl;
        return;
    }

    // 頂点・インデックス・テクスチャは、CGmdlMeshRenderer::Init で m_renderer 側へ移される
    // そのため、mesh は LoadModel を抜けたときに破棄してよい
    m_renderer = std::make_unique<CGmdlMeshRenderer>();
    m_renderer->Init(mesh);
}

//----------------------------------------------------------------------------
//! 向きと目標の速さを指定した、加速と減速のある位置の移動
//----------------------------------------------------------------------------
void Character::MoveInDirection(const Vector3& direction, float targetSpeedPerSec, float accelerationPerSec2, float deltaTimeSec)
{
    // 目標の速度へ一度に変えると、動き出しと止まり方が1フレームで切り替わる
    // 1フレームで変える量は、加速度と経過時間の積までにする
    const Vector3 targetVelocityPerSec     = direction * targetSpeedPerSec;
    const Vector3 velocityDifferencePerSec = targetVelocityPerSec - m_velocityPerSec;
    const float   differenceLengthPerSec   = velocityDifferencePerSec.Length();
    const float   maxChangePerSec          = accelerationPerSec2 * deltaTimeSec;

    // 残りの差が1フレームで変える量以下のときは、目標の速度にそろえる
    // そろえないと、速度が目標を超えるフレームができ、止まるときに速度がちょうど 0 にならない
    if (differenceLengthPerSec <= maxChangePerSec)
    {
        m_velocityPerSec = targetVelocityPerSec;
    }
    else
    {
        // else では差の長さが maxChangePerSec（0 以上）より大きいため、差の長さで割っても 0 で割ることはない
        m_velocityPerSec += velocityDifferencePerSec / differenceLengthPerSec * maxChangePerSec;
    }

    // 経過時間を掛けて、フレームレートが変わっても1秒に進む距離をそろえる
    m_srt.pos += m_velocityPerSec * deltaTimeSec;
}

//----------------------------------------------------------------------------
//! 体の左右の角度を、向かせたい向きへ少しずつ回す
//----------------------------------------------------------------------------
void Character::TurnToward(const Vector3& direction, float turnRatePerFrame)
{
    // 止まっているときは回さない。atan2(0, 0) の結果が 0 になり、手を離すたびに +Z を向いてしまうため
    if (direction.x * direction.x + direction.z * direction.z < FLT_EPSILON)
    {
        return;
    }

    // モデルは rot.y が 0 のとき +Z を向き、増えると上から見て右回りに回るため、向き (x, z) の角度は atan2(x, z)
    const float targetYawRad = std::atan2(direction.x, direction.z);

    // 差を -π〜π に入れ直して近いほうへ回る。入れ直さないと、170° → -170° で 340° の遠回りになる
    // 回したあとの角度も -π〜π に入れ直し、回るたびに角度が大きくなり続けないようにする
    const float yawDifferenceRad = DirectX::XMScalarModAngle(targetYawRad - m_srt.rot.y);
    m_srt.rot.y = DirectX::XMScalarModAngle(m_srt.rot.y + yawDifferenceRad * turnRatePerFrame);
}