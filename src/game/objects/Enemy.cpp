//----------------------------------------------------------------------------
//! @file  Enemy.cpp
//! @brief 敵のキャラクター Enemy の実装
//----------------------------------------------------------------------------
#include "Enemy.h"

#include <chrono>    // マイクロ秒から秒への変換
#include <cmath>     // std::sin・std::cos

#include "../../system/DebugUI.h"        // DebugUI::IsVisible
#include "../../system/imgui/imgui.h"    // ImGui::SeparatorText、ImGui::Text
#include "Player.h"                      // GetGameObject<Player> の型の判定に完全な型が必要
#include "StageLayout.h"                 // GetGameObject<StageLayout> の型の判定に完全な型が必要

namespace
{
    //============================================================================
    //! @name 見た目の素材
    //============================================================================
    //!@{

    //! 実行ファイルの作業フォルダからの相対パス。テクスチャはこのファイルの中に入っている
    constexpr const char* MODEL_PATH = "assets/model/guard/guardPBR.gmdl";

    //!@}
    //============================================================================
    //! @name 視界
    //============================================================================
    //!@{

    //! 足元から目までの高さ。大人が立ったときの目の高さとして 1.6m の仮の値
    //! TODO: 警備員のモデルの目の高さに合わせて決め直す
    constexpr float EYE_HEIGHT = 1.6f;

    //!@}

}    // namespace

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
Enemy::Enemy(SceneBase* owningScene)
    : Character(owningScene)
{
}

//----------------------------------------------------------------------------
//! シーンに入ったときの準備
//----------------------------------------------------------------------------
void Enemy::Init()
{
    LoadModel(MODEL_PATH);
}

//----------------------------------------------------------------------------
//! 1フレームぶんの状態の更新
//----------------------------------------------------------------------------
void Enemy::Update(std::uint64_t deltaTimeMicrosec)
{
    // 土台から渡される時間はマイクロ秒の整数のため、秒の小数で持つ反応の秒数と比べられるように直す
    const float deltaTimeSec = std::chrono::duration<float>(std::chrono::microseconds(deltaTimeMicrosec)).count();

    // TODO: 巡回の道を歩く処理を入れる。入れるまでは、出てきた位置に立ったままにする

    // プレイヤーかステージの配置が無いフレームは、前のフレームの判定の結果のままにする
    const Player*      player      = m_ownerscene->GetGameObject<Player>();
    const StageLayout* stageLayout = m_ownerscene->GetGameObject<StageLayout>();

    if (player == nullptr || stageLayout == nullptr)
    {
        return;
    }

    const Vector3 eyePosition = m_srt.pos + Vector3(0.0f, EYE_HEIGHT, 0.0f);

    m_sightSensor.UpdateTargetVisibility(
        eyePosition,
        CalculateForward(),
        player->GetSightTargetPosition(),
        stageLayout->GetBoxColliders()
    );

    UpdateState(deltaTimeSec);
}

//----------------------------------------------------------------------------
//! 視界に映っている範囲と、映り続けている秒数からの状態の決定
//----------------------------------------------------------------------------
void Enemy::UpdateState(float deltaTimeSec)
{
    // 範囲が変わっても秒数を 0 に戻さないのは、遠い範囲で見ていた相手が近づいたときに、遠い範囲で見ていた秒数のぶん早く見つけるため
    switch (m_sightSensor.GetTargetVisibility())
    {
    case SightSensor::TargetVisibility::OutOfSight:
        // TODO: 見つけたあとに視界の外へ出たときは、気づいていない状態ではなく、見失って探す状態にする
        m_targetVisibleTimeSec = 0.0f;
        m_state                = State::Unaware;
        break;
    case SightSensor::TargetVisibility::InFarSight:
        m_targetVisibleTimeSec += deltaTimeSec;

        // 気づいていないときだけ怪しむ状態に上げる。見つけた相手が遠い範囲へ下がっても、見つけたままにするため
        if (m_state == State::Unaware && m_targetVisibleTimeSec >= m_farReactionTimeSec)
        {
            m_state = State::Suspicious;
        }
        break;
    case SightSensor::TargetVisibility::InNearSight:
        m_targetVisibleTimeSec += deltaTimeSec;

        if (m_targetVisibleTimeSec >= m_nearReactionTimeSec)
        {
            m_state = State::Detected;
        }
        break;
    }
}

//----------------------------------------------------------------------------
//! モデルと、F1 の調整モードのときだけ視界の扇の描画
//----------------------------------------------------------------------------
void Enemy::Draw(std::uint64_t deltaTimeMicrosec)
{
    // モデルを描く処理は Character::Draw にあるため、上書きしても最初に呼ぶ。呼ばないとモデルが消える
    Character::Draw(deltaTimeMicrosec);

    // 視界の扇は、見つける判定を目で確かめるための線で、遊ぶ人には見せない
    if (!DebugUI::IsVisible())
    {
        return;
    }

    m_sightSensor.DrawViewFan(m_srt.pos, CalculateForward());
}

//----------------------------------------------------------------------------
//! 上から見た正面の向き
//----------------------------------------------------------------------------
Vector3 Enemy::CalculateForward() const
{
    // Character::TurnToward と同じく、rot.y が 0 のときに +Z を向き、増えると上から見て右回りに回る決まりで向きを作る
    return Vector3(std::sin(m_srt.rot.y), 0.0f, std::cos(m_srt.rot.y));
}

//----------------------------------------------------------------------------
//! シーンから消えるときの後片付け
//----------------------------------------------------------------------------
void Enemy::Dispose()
{
    // モデルは Character のデストラクターで破棄されるため、ここで解放するものはない
}

//----------------------------------------------------------------------------
//! 今の状態の文字の表示
//----------------------------------------------------------------------------
void Enemy::DrawDebugUI()
{
    ImGui::SeparatorText("Enemy");

    // 扇の色だけでは、視界の範囲と状態のどちらが変わったのかを見分けられないため、状態を文字でも出す
    switch (m_state)
    {
    case State::Unaware:
        ImGui::Text("State: Unaware");
        break;
    case State::Suspicious:
        ImGui::Text("State: Suspicious");
        break;
    case State::Detected:
        ImGui::Text("State: Detected");
        break;
    }

    // 反応の秒数は仮の値のため、映り続けている秒数を見ながら決め直す
    ImGui::Text("Visible Time: %.2f s", m_targetVisibleTimeSec);
}
