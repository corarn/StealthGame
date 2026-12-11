//----------------------------------------------------------------------------
//! @file  GameFlow.cpp
//! @brief ゲーム本編の進み具合を持つ GameFlow の実装
//----------------------------------------------------------------------------
#include "GameFlow.h"

#include <chrono>

#include "../../system/imgui/imgui.h"
#include "../../system/Inputmanager.h"
#include "../../system/scenemanager.h"

namespace
{
    //! 見つかってから失敗にするまでの秒数。敵の頭の上の印を見て、見つかったとわかるための間
    //! 1.2秒は仮の値。遊んで確かめながら決め直す
    constexpr float SPOTTED_PAUSE_SEC = 1.2f;

    //! REGISTER_CLASS(GameScene) で登録された、ゲーム本編のシーンの名前
    constexpr const char* GAME_SCENE_NAME = "GameScene";

    //! リトライで作り直したシーンを、タイトルを飛ばしてプレイ中から始めるための文字列
    //! 「名前=値」の形は、Unreal Engine の OpenLevel の Options にならった
    constexpr const char* START_PLAYING_SCENE_OPTIONS = "start=playing";
}    // namespace

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
GameFlow::GameFlow(SceneBase* owningScene)
    : GameObject(owningScene)
{
}

//----------------------------------------------------------------------------
//! リトライで作り直したシーンなら、タイトルを飛ばしてプレイ中から始める
//----------------------------------------------------------------------------
void GameFlow::Init()
{
    if (SceneManager::GetCurrentSceneOptions() == START_PLAYING_SCENE_OPTIONS)
    {
        m_state = State::Playing;
    }
}

//----------------------------------------------------------------------------
//! Enter でプレイを始め、見つかってから間を置いて失敗にし、失敗のあとは R でリトライ、Enter でタイトルへ戻す
//----------------------------------------------------------------------------
void GameFlow::Update(std::uint64_t deltaTimeMicrosec)
{
    switch (m_state)
    {
    case State::Title:
        // 押しっぱなしのまま次の画面まで進まないよう、押した瞬間のフレームだけを見る
        if (CInputManager::GetInstance().IsKeyTriggered(DIK_RETURN))
        {
            m_state = State::Playing;
        }
        break;
    case State::Playing:
        // プレイ中から見つかった直後への切り替えは、NotifyPlayerSpotted の呼び出しで行う
        break;
    case State::Spotted:
    {
        // 引数の時間はマイクロ秒の整数のため、SPOTTED_PAUSE_SEC と比べられるよう、秒の小数に直す
        const float deltaTimeSec = std::chrono::duration<float>(std::chrono::microseconds(deltaTimeMicrosec)).count();
        m_spottedTimeSec += deltaTimeSec;
        if (m_spottedTimeSec >= SPOTTED_PAUSE_SEC)
        {
            m_state = State::Failed;
        }
        break;
    }
    case State::Failed:
        // 同じシーンを作り直して、プレイヤーと敵を最初の位置に戻す
        if (CInputManager::GetInstance().IsKeyTriggered(DIK_R))
        {
            SceneManager::RequestSceneChange(GAME_SCENE_NAME, START_PLAYING_SCENE_OPTIONS);
        }
        else if (CInputManager::GetInstance().IsKeyTriggered(DIK_RETURN))
        {
            SceneManager::RequestSceneChange(GAME_SCENE_NAME);
        }
        break;
    }
}

//----------------------------------------------------------------------------
//! 進み具合には見た目が無いため、何も描かない
//----------------------------------------------------------------------------
void GameFlow::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
}

//----------------------------------------------------------------------------
//! シーンから消えるときの後片付け
//----------------------------------------------------------------------------
void GameFlow::Dispose()
{
    // m_state は値だけのため、解放するものはない
}

//----------------------------------------------------------------------------
//! 今の状態を文字で表示する
//----------------------------------------------------------------------------
void GameFlow::DrawDebugUI()
{
    ImGui::SeparatorText("Game Flow");

    // プレイヤーと敵が動かないとき、原因が今の状態なのかを文字で見分けるため
    switch (m_state)
    {
    case State::Title:
        ImGui::Text("State: Title");
        break;
    case State::Playing:
        ImGui::Text("State: Playing");
        break;
    case State::Spotted:
        ImGui::Text("State: Spotted (%.2f s)", m_spottedTimeSec);
        break;
    case State::Failed:
        ImGui::Text("State: Failed");
        break;
    }
}

//----------------------------------------------------------------------------
//! 画面に重ねる文字を選ぶための、今の段階
//----------------------------------------------------------------------------
GameFlow::State GameFlow::GetState() const
{
    return m_state;
}

//----------------------------------------------------------------------------
//! プレイヤーの操作と敵の見張りを動かしてよいか
//----------------------------------------------------------------------------
bool GameFlow::IsPlaying() const
{
    return m_state == State::Playing;
}

//----------------------------------------------------------------------------
//! scene の中の GameFlow が、プレイ中か
//----------------------------------------------------------------------------
bool GameFlow::IsPlayingIn(SceneBase* scene)
{
    const GameFlow* gameFlow = scene->GetGameObject<GameFlow>();
    return gameFlow != nullptr && gameFlow->IsPlaying();
}

//----------------------------------------------------------------------------
//! プレイ中なら、見つかった直後の段階にする
//----------------------------------------------------------------------------
void GameFlow::NotifyPlayerSpotted()
{
    if (m_state != State::Playing)
    {
        return;
    }
    m_state = State::Spotted;
}