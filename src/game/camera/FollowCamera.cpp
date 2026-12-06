//----------------------------------------------------------------------------
//! @file  FollowCamera.cpp
//! @brief プレイヤーを後ろ上から映すカメラ FollowCamera の実装
//----------------------------------------------------------------------------
#include "FollowCamera.h"

#include <algorithm>   // std::clamp、std::max
#include <cmath>       // std::sin、std::cos
#include <iostream>    // std::cout

#include "../objects/Player.h"    // GetGameObject<Player> の型の判定に完全な型が必要
#include "../../system/Inputmanager.h"    // マウスの動いた量を読む CInputManager

namespace
{
    //============================================================================
    //! @name プレイヤーを映す位置
    //============================================================================
    //!@{

    //! 足元から注視点までのずれ（メートル）。UE の USpringArmComponent::TargetOffset に当たる。
    //! 高さはプレイヤーの身長 1.78m の 9 割で、頭の高さ
    constexpr Vector3 TARGET_OFFSET = Vector3(0.0f, 1.6f, 0.0f);

    //! 注視点からカメラまでの距離（メートル）。UE の USpringArmComponent::TargetArmLength に当たる。
    //! TODO: この値では足元が画面の下で切れるため、歩けるようになってから画面を見て決め直す
    constexpr float TARGET_ARM_LENGTH = 2.9f;

    //! 見下ろせる限界。真下の -90° では視線とカメラの上向き (0, 1, 0) が重なり、画面の上を決められなくなるため、1° 手前で止める
    constexpr float MIN_PITCH_RAD = DirectX::XMConvertToRadians(-89.0f);

    //! 見上げられる限界。理由は MIN_PITCH_RAD と同じ。
    //! TODO: 深く見上げるとカメラがプレイヤーの 1m 以内に入り、土台の nearPlane（1m）で体が切れて見えるため、画面を見て決め直す
    constexpr float MAX_PITCH_RAD = DirectX::XMConvertToRadians(89.0f);

    //! カメラが下がれる一番低い高さ（メートル）。カメラが床に当たる仕組みがまだ無いので、見上げたときに床の下から映さないようにここで止める。値は AI 版と同じ。
    //! TODO: 壁に当たる仕組みを作るときに、床もそちらで扱うか決める
    constexpr float MIN_CAMERA_HEIGHT = 0.15f;

    //!@}

}    // namespace

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
FollowCamera::FollowCamera(SceneBase* owningScene)
    : GameObject(owningScene)
{
}

//----------------------------------------------------------------------------
//! シーンに入ったときの準備
//----------------------------------------------------------------------------
void FollowCamera::Init()
{
    // 定数バッファを作れなかった場合、PBR シェーダーへカメラの位置が送られず描画結果が正しくならないため、原因をコンソールに残す
    if (!m_environment.Init())
    {
        std::cout << "FollowCamera: CEnvironmentCube の定数バッファを作れなかった" << std::endl;
    }
}

//----------------------------------------------------------------------------
//! 1フレームぶんの状態の更新
//----------------------------------------------------------------------------
void FollowCamera::Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    // 映す位置は Draw で決める。理由は FollowCamera のクラスの解説にある
    // 向きはプレイヤーの位置を使わないので、Update で変えてよい
    // マウスの量は「このフレームで手が動いた量」なので、WASD の移動と違って時間を掛けない。掛けると、1秒に30回の画面では60回の画面の2倍回ってしまう
    const CInputManager& input = CInputManager::GetInstance();
    m_yawRad += static_cast<float>(input.GetMouseDeltaX()) * m_mouseSensitivityRadPerDot;

    // Pitch は＋が上を見る向き。マウスを下へ動かすと縦の量は正になるので、引いて「下へ動かすと下を見る」にする
    m_pitchRad -= static_cast<float>(input.GetMouseDeltaY()) * m_mouseSensitivityRadPerDot;
    m_pitchRad  = std::clamp(m_pitchRad, MIN_PITCH_RAD, MAX_PITCH_RAD);
}

//----------------------------------------------------------------------------
//! プレイヤーを映す位置の決定と、GPU への視点の転送
//----------------------------------------------------------------------------
void FollowCamera::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    // プレイヤーがいないフレームは前のフレームの位置のまま送り、ほかの物の描画を止めない
    const Player* player = m_ownerscene->GetGameObject<Player>();
    if (player != nullptr)
    {
        // m_yawRad の向きの真後ろから映すため、前方向を m_pitchRad だけ上下に傾けた視線を、注視点から逆向きに TARGET_ARM_LENGTH だけ戻った位置に置く
        // 前方向は (sin(yaw) × cos(pitch), sin(pitch), cos(yaw) × cos(pitch))。yaw も pitch も 0 のとき +Z
        const SRT playerSrt       = player->getSRT();
        const Vector3 pivot       = playerSrt.pos + TARGET_OFFSET;
        const Vector3 viewForward = Vector3(
            std ::sin(m_yawRad) * std::cos(m_pitchRad),
            std::sin(m_pitchRad),
            std ::cos(m_yawRad) * std::cos(m_pitchRad));

        // 見上げたときにカメラが床の下へ行かないよう、高さだけ MIN_CAMERA_HEIGHT で止める（横の位置はそのまま）
        Vector3 cameraPosition = pivot - viewForward * TARGET_ARM_LENGTH;
        cameraPosition.y = std::max(cameraPosition.y, MIN_CAMERA_HEIGHT);

        m_camera.SetPosition(cameraPosition);
        m_camera.SetLookat(pivot);
    }

    // CEnvironmentCube::Update は m_camera の確定後の位置を読むため、m_camera.Draw より後に呼ぶ
    m_camera.Draw();
    m_environment.Update(m_camera);
    m_environment.Bind();
}

//----------------------------------------------------------------------------
//! シーンから消えるときの後片付け
//----------------------------------------------------------------------------
void FollowCamera::Dispose()
{
    // m_camera と m_environment は FollowCamera と一緒に破棄されるため、ここで解放するものはない
}

//----------------------------------------------------------------------------
//! 左右の向きの指定
//----------------------------------------------------------------------------
void FollowCamera::SetYawRad(float yawRad)
{
    m_yawRad = yawRad;
}
