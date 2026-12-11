//----------------------------------------------------------------------------
//! @file  Player.cpp
//! @brief プレイヤーが操作するキャラクター Player の実装
//----------------------------------------------------------------------------
#include "Player.h"

#include <cfloat>
#include <chrono>
#include <cmath>

#include "../input/LookController.h"
#include "../../system/imgui/imgui.h"
#include "../../system/Inputmanager.h"
#include "GameFlow.h"

namespace
{
    //============================================================================
    //! @name 見た目の素材
    //============================================================================
    //!@{

    //! 実行ファイルの作業フォルダからの相対パス。テクスチャはこのファイルの中に入っている
    constexpr const char* MODEL_PATH = "assets/model/player/playerPBR.gmdl";

    //!@}
    //============================================================================
    //! @name 敵の視線を向ける位置
    //============================================================================
    //!@{

    //! 足元から胸までの高さ。大人が立ったときの胸の高さとして 1.0m の仮の値
    //! TODO: しゃがむ姿勢を入れる場合は、しゃがんだときの胸の高さを別に持つ
    constexpr float SIGHT_TARGET_HEIGHT = 1.0f;

    //!@}
    //============================================================================
    //! @name 調整用のスライダーの端
    //============================================================================
    //!@{

    //! スライダーで選べる一番遅い速さ（メートル毎秒）。0 だと動かなくなり、触って確かめられなくなる
    constexpr float MIN_MOVE_SPEED_PER_SEC = 0.5f;

    //! スライダーで選べる一番速い速さ（メートル毎秒）。人が全力で走る約 8m/s まで試せる
    constexpr float MAX_MOVE_SPEED_PER_SEC = 8.0f;

    //! スライダーで選べる一番小さい加速度（メートル毎秒毎秒）
    //! 3 では、走る速さ 3m/s まで約 1 秒かかる。これより小さい値では、動き出すまでが遅すぎて操作に使えない
    constexpr float MIN_ACCELERATION_PER_SEC2 = 3.0f;

    //! スライダーで選べる一番大きい加速度（メートル毎秒毎秒）
    //! 100 では、走る速さ 3m/s まで約 2 フレームになり、加速と減速の無い動きとほぼ同じ見た目を試せる
    constexpr float MAX_ACCELERATION_PER_SEC2 = 100.0f;

    //! スライダーで選べる一番小さい回る割合。0 だと体が回らなくなる
    constexpr float MIN_TURN_RATE_PER_FRAME = 0.05f;

    //!@}

}    // namespace

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
Player::Player(SceneBase* owningScene)
    : Character(owningScene)
{
}

//----------------------------------------------------------------------------
//! シーンに入ったときの準備
//----------------------------------------------------------------------------
void Player::Init()
{
    LoadModel(MODEL_PATH);
}

//----------------------------------------------------------------------------
//! 1フレームぶんの状態の更新
//----------------------------------------------------------------------------
void Player::Update(std::uint64_t deltaTimeMicrosec)
{
    // タイトル中に WASD を押しても、プレイヤーが歩き出さないようにする
    if (!GameFlow::IsPlayingIn(m_ownerscene))
    {
        return;
    }

    // 引数の時間はマイクロ秒の整数のため、メートル毎秒の速さと掛けられるよう、秒の小数に直す
    const float deltaTimeSec = std::chrono::duration<float>(std::chrono::microseconds(deltaTimeMicrosec)).count();

    // 見る向きがわからないと画面の奥の向きを計算できないため、LookController が無いフレームは歩かない
    const LookController* lookController = m_ownerscene->GetGameObject<LookController>();
    if (lookController == nullptr)
    {
        return;
    }

    // W で画面の奥へ進むよう、キーの向きを、見る向き（Yaw）の前と右に置き換える
    // 前と右は Y が 0 で長さ 1、しかも直角なので、斜めに押しても長さ 1 のまま（正規化し直さなくてよい）
    const float     yawRad          = lookController->GetYawRad();
    const Vector3   forward         = Vector3(std::sin(yawRad), 0.0f, std::cos(yawRad));
    const Vector3   right           = Vector3(std::cos(yawRad), 0.0f, -std::sin(yawRad));
    const MoveInput moveInput       = ReadMoveInput();
    const Vector3   moveDirection   = forward * moveInput.m_direction.z + right * moveInput.m_direction.x;
    const float     moveSpeedPerSec = moveInput.m_isWalking ? m_walkSpeedPerSec : m_runSpeedPerSec;

    MoveInDirection(moveDirection, moveSpeedPerSec, m_accelerationPerSec2, deltaTimeSec);
    TurnToward     (moveDirection, m_turnRatePerFrame);
}

//----------------------------------------------------------------------------
//! WASD キーと Shift キーからの、移動の入力の読み取り
//----------------------------------------------------------------------------
Player::MoveInput Player::ReadMoveInput() const
{
    const CInputManager& input = CInputManager::GetInstance();

    // 逆向きのキーを同時に押した場合に打ち消し合うよう、代入ではなく足し引きにする
    Vector3 direction{};
    if (input.IsKeyPressed(DIK_W))
    {
        direction.z += 1.0f;
    }
    if (input.IsKeyPressed(DIK_S))
    {
        direction.z -= 1.0f;
    }
    if (input.IsKeyPressed(DIK_D))
    {
        direction.x += 1.0f;
    }
    if (input.IsKeyPressed(DIK_A))
    {
        direction.x -= 1.0f;
    }

    // 斜めのときに速くならないよう長さを1にそろえる。長さ0は向きが無く長さ1にできないため、そのまま返す
    if (direction.LengthSquared() >= FLT_EPSILON)
    {
        direction.Normalize();
    }

    const MoveInput moveInput
    {
        .m_direction = direction,                         // 長さ 1 にそろえた向き。どのキーも押していない場合は長さ 0
        .m_isWalking = input.IsKeyPressed(DIK_LSHIFT),    // ふだんは走り、Shift を押している間だけ静かに歩く
    };
    return moveInput;
}

//----------------------------------------------------------------------------
//! シーンから消えるときの後片付け
//----------------------------------------------------------------------------
void Player::Dispose()
{
    // モデルは Character のデストラクターで破棄されるため、ここで解放するものはない
}

//----------------------------------------------------------------------------
//! 歩く速さ・走る速さ・加速度・回る割合のスライダーの表示
//----------------------------------------------------------------------------
void Player::DrawDebugUI()
{
    ImGui::SeparatorText("Player");

    // 端を固定の数にし、どのスライダーを動かしても、ほかのスライダーのつまみが動かないようにする
    // 歩くと走るは端が同じなので、つまみの位置をそのまま見比べられる
    // AlwaysClamp：Ctrl+クリックで数字を打ったときも、端の外に出さない
    ImGui::SliderFloat("Walk Speed (m/s)",     &m_walkSpeedPerSec,     MIN_MOVE_SPEED_PER_SEC,    MAX_MOVE_SPEED_PER_SEC,    "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Run Speed (m/s)",      &m_runSpeedPerSec,      MIN_MOVE_SPEED_PER_SEC,    MAX_MOVE_SPEED_PER_SEC,    "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Acceleration (m/s^2)", &m_accelerationPerSec2, MIN_ACCELERATION_PER_SEC2, MAX_ACCELERATION_PER_SEC2, "%.1f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Turn Rate (/frame)",   &m_turnRatePerFrame,    MIN_TURN_RATE_PER_FRAME,   1.0f,                      "%.2f", ImGuiSliderFlags_AlwaysClamp);
}

//----------------------------------------------------------------------------
//! 敵の視線を向ける位置
//----------------------------------------------------------------------------
Vector3 Player::GetSightTargetPosition() const
{
    return m_srt.pos + Vector3(0.0f, SIGHT_TARGET_HEIGHT, 0.0f);
}
