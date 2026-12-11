//----------------------------------------------------------------------------
//! @file  FollowCamera.cpp
//! @brief プレイヤーを後ろ上から映すカメラ FollowCamera の実装
//----------------------------------------------------------------------------
#include "FollowCamera.h"

#include <algorithm>
#include <cmath>
#include <iostream>

#include "../input/LookController.h"
#include "../objects/Player.h"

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
    //! 4.0 では、足元が画面の下の端より、画面の高さの約 6% 上に映る
    //! 縦の視野角 45° のカメラで、見下ろす角度が最初の 12° のときの値
    //! 約 3.5 より短いと足元が画面の下で切れ、長くするほどプレイヤーが小さく映る
    constexpr float TARGET_ARM_LENGTH = 4.0f;

    //! カメラが下がれる一番低い高さ（メートル）。見上げたときに、床の下から映さないための値
    //! 0.15m は、床のすぐ上に置くための仮の値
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
    // 定数バッファを作れなかった場合は、PBR シェーダーへカメラの位置が送られず、描画結果が正しくならない
    // 原因を見つけられるよう、コンソールに出力する
    if (!m_environment.Init())
    {
        std::cout << "FollowCamera: CEnvironmentCube の定数バッファを作れなかった" << std::endl;
    }
}

//----------------------------------------------------------------------------
//! 何もしない。映す位置は Draw で決める
//----------------------------------------------------------------------------
void FollowCamera::Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
}

//----------------------------------------------------------------------------
//! プレイヤーを映す位置の決定と、GPU への視点の転送
//----------------------------------------------------------------------------
void FollowCamera::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    // プレイヤーか LookController が無いフレームでも、前のフレームの位置で視点を送る。ほかの物の描画を止めないため
    const Player* player                 = m_ownerscene->GetGameObject<Player>();
    const LookController* lookController = m_ownerscene->GetGameObject<LookController>();
    if (player != nullptr && lookController != nullptr)
    {
        // 見る向きの真後ろから映すため、注視点から視線の逆向きへ TARGET_ARM_LENGTH だけ戻った位置にカメラを置く
        // 視線の向きは (sin(yaw) × cos(pitch), sin(pitch), cos(yaw) × cos(pitch))。yaw も pitch も 0 のとき +Z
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

//----------------------------------------------------------------------------
//! ワールド座標の位置が、画面のどのピクセルに映るか
//----------------------------------------------------------------------------
bool FollowCamera::ProjectToScreen(const Vector3& worldPosition, Vector2* screenPositionPx) const
{
    // w を 1 にして、ビュー行列の平行移動も掛かるようにする
    const Vector4   homogeneousPosition = Vector4(worldPosition.x, worldPosition.y, worldPosition.z, 1.0f);
    const Matrix4x4 viewProjection      = m_camera.GetViewMatrix() * m_camera.GetProjMatrix();
    const Vector4   clipPosition        = Vector4::Transform(homogeneousPosition, viewProjection);

    // XMMatrixPerspectiveFovLH の w はカメラから見た奥行きのため、0 以下はカメラの後ろか真横
    if (clipPosition.w <= 0.0f)
    {
        return false;
    }

    // w で割ると、画面の左端と下端が -1、右端と上端が 1 になる
    // 幅 2 の範囲を 2 で割って 0〜1 にしてから、画面の幅と高さを掛ける
    // 画面のピクセルは y が下向きのため、上下を反転する
    const float ndcX           = clipPosition.x / clipPosition.w;
    const float ndcY           = clipPosition.y / clipPosition.w;
    const float screenWidthPx  = static_cast<float>(Application::GetWidth());
    const float screenHeightPx = static_cast<float>(Application::GetHeight());
    screenPositionPx->x = (ndcX + 1.0f) / 2.0f * screenWidthPx;
    screenPositionPx->y = (1.0f - ndcY) / 2.0f * screenHeightPx;
    return true;
}
