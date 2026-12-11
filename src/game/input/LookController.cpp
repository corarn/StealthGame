//----------------------------------------------------------------------------
//! @file  LookController.cpp
//! @brief マウスの動きで見る向きを変えるためのクラス LookController の実装
//----------------------------------------------------------------------------
#include "LookController.h"

#include <algorithm>

#include "../../system/DebugUI.h"
#include "../../system/Inputmanager.h"
#include "../objects/GameFlow.h"

namespace
{
    //============================================================================
    //! @name 上下の向きの限界
    //============================================================================
    //!@{

    //! 見下ろせる限界。真下の -90° では、視線とカメラの上向き (0, 1, 0) が重なり、画面の上を決められない
    //! そのため、1° 手前で止める
    constexpr float MIN_PITCH_RAD = DirectX::XMConvertToRadians(-89.0f);

    //! 見上げられる限界。理由は MIN_PITCH_RAD と同じ
    //! TODO: 画面を見て決め直す
    //! 深く見上げると、カメラがプレイヤーの 1m 以内に入り、camera.cpp の nearPlane（1m）で体が切れて見える
    constexpr float MAX_PITCH_RAD = DirectX::XMConvertToRadians(89.0f);

    //!@}

}    // namespace

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
LookController::LookController(SceneBase* owningScene)
    : GameObject(owningScene)
{
}

//----------------------------------------------------------------------------
//! シーンに入ったときの準備。GameObject で = 0 のため書くが、準備するものは無い
//----------------------------------------------------------------------------
void LookController::Init()
{
}

//----------------------------------------------------------------------------
//! マウスの動いた量で、向きを更新する
//----------------------------------------------------------------------------
void LookController::Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    // タイトル中にマウスを動かしても、プレイを始めたときの見る向きがずれないようにする
    if (!GameFlow::IsPlayingIn(m_ownerscene))
    {
        return;
    }

    // 調整用の窓を出している間はマウスをスライダーの操作に使うため、見る向きを変えない
    if (DebugUI::IsVisible())
    {
        return;
    }

    // マウスの量は「このフレームで手が動いた量」なので、WASD の移動と違って時間を掛けない
    // 掛けると、1秒に30回の画面では、60回の画面の2倍回ってしまう
    const CInputManager& input = CInputManager::GetInstance();
    m_yawRad += static_cast<float>(input.GetMouseDeltaX()) * m_mouseSensitivityRadPerDot;

    // Pitch は＋が上を見る向き。マウスを下へ動かすと縦の量は正になるので、引いて「下へ動かすと下を見る」にする
    m_pitchRad -= static_cast<float>(input.GetMouseDeltaY()) * m_mouseSensitivityRadPerDot;
    m_pitchRad  = std::clamp(m_pitchRad, MIN_PITCH_RAD, MAX_PITCH_RAD);
}

//----------------------------------------------------------------------------
//! 見た目が無いため何も描かない。GameObject で = 0 のため書く
//----------------------------------------------------------------------------
void LookController::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
}

//----------------------------------------------------------------------------
//! シーンから消えるときの後片付け。GameObject で = 0 のため書くが、解放するものは無い
//----------------------------------------------------------------------------
void LookController::Dispose()
{
}

//----------------------------------------------------------------------------
//! 左右の向き（Yaw）を指定する
//----------------------------------------------------------------------------
void LookController::SetYawRad(float yawRad)
{
    m_yawRad = yawRad;
}

//----------------------------------------------------------------------------
//! 左右の向き（Yaw）の読み取り
//----------------------------------------------------------------------------
float LookController::GetYawRad() const
{
    return m_yawRad;
}

//----------------------------------------------------------------------------
//! 上下の向き（Pitch）の読み取り
//----------------------------------------------------------------------------
float LookController::GetPitchRad() const
{
    return m_pitchRad;
}
