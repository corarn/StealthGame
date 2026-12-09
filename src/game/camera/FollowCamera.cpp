//----------------------------------------------------------------------------
//! @file  FollowCamera.cpp
//! @brief プレイヤーを後ろ上から映すカメラ FollowCamera の実装
//----------------------------------------------------------------------------
#include "FollowCamera.h"

#include <algorithm>   // std::max
#include <cmath>       // std::sin、std::cos
#include <iostream>    // std::cout

#include "../input/LookController.h"    // GetGameObject<LookController> の型の判定と、向きの読み取りに完全な型が必要
#include "../objects/Player.h"          // GetGameObject<Player> の型の判定に完全な型が必要

namespace
{
    //============================================================================
    //! @name プレイヤーを映す位置
    //============================================================================
    //!@{

    //! 足元から注視点までのずれ（メートル）。UE の USpringArmComponent::TargetOffset に当たる
    //! 高さはプレイヤーの身長 1.78m の 9 割で、頭の高さ
    constexpr Vector3 TARGET_OFFSET = Vector3(0.0f, 1.6f, 0.0f);

    //! 注視点からカメラまでの距離（メートル）。UE の USpringArmComponent::TargetArmLength に当たる
    //! 4.0 は、縦の視野角 45° のカメラで最初の見下ろす角度が 12° のときに、足元が画面の下の端から画面の高さの約 6% 上に映る長さ
    //! 約 3.5 より短いと足元が画面の下で切れ、長くするほどプレイヤーが小さく映る
    constexpr float TARGET_ARM_LENGTH = 4.0f;

    //! カメラが下がれる一番低い高さ（メートル）。カメラが床に当たる仕組みがまだ無いので、見上げたときに床の下から映さないようにここで止める。値は床のすぐ上に置くための仮の値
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
//! 1フレームぶんの状態の更新。映す位置は Draw で決めるため、何もしない
//----------------------------------------------------------------------------
void FollowCamera::Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    // 映す位置は Draw で決める。理由は FollowCamera のクラスの解説にある
}

//----------------------------------------------------------------------------
//! プレイヤーを映す位置の決定と、GPU への視点の転送
//----------------------------------------------------------------------------
void FollowCamera::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    // プレイヤーか LookController が無いフレームは前のフレームの位置のまま送り、ほかの物の描画を止めない
    const Player* player                 = m_ownerscene->GetGameObject<Player>();
    const LookController* lookController = m_ownerscene->GetGameObject<LookController>();
    if (player != nullptr && lookController != nullptr)
    {
        // 見る向き yawRad の真後ろから映すため、前方向を pitchRad だけ上下に傾けた視線を、注視点から逆向きに TARGET_ARM_LENGTH だけ戻った位置に置く
        // 前方向は (sin(yaw) × cos(pitch), sin(pitch), cos(yaw) × cos(pitch))。yaw も pitch も 0 のとき +Z
        const float yawRad        = lookController->GetYawRad();
        const float pitchRad      = lookController->GetPitchRad();
        const SRT playerSrt       = player->getSRT();
        const Vector3 pivot       = playerSrt.pos + TARGET_OFFSET;
        const Vector3 viewForward = Vector3(
            std::sin(yawRad) * std::cos(pitchRad),
            std::sin(pitchRad),
            std::cos(yawRad) * std::cos(pitchRad)
        );

        // 見上げたときにカメラが床の下へ行かないよう、高さだけ MIN_CAMERA_HEIGHT で止める（横の位置はそのまま）
        Vector3 cameraPosition = pivot - viewForward * TARGET_ARM_LENGTH;
        cameraPosition.y = std::max(cameraPosition.y, MIN_CAMERA_HEIGHT);

        m_camera.SetPosition(cameraPosition);
        m_camera.SetLookat(pivot);
    }

    // CEnvironmentCube::Update では m_camera の確定後の位置が読まれるため、m_camera.Draw より後に呼ぶ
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
