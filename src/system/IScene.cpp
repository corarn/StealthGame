//----------------------------------------------------------------------------
//! @file  IScene.cpp
//! @brief シーンの共通の土台 SceneBase の実装
//----------------------------------------------------------------------------
#include "IScene.h"

#include "../gameobject/gameobject.h"    // GameObject の関数を呼ぶために必要。gameobject.h が IScene.h を読んでいるため、IScene.h ではなくここで読む
#include "imgui/imgui.h"                 // ImGui::Begin・ImGui::End
#include "PostProcess.h"

namespace
{
    //! 調整用の窓の名前。土台の DebugUI::Render が出す "Debug Information" の窓と分ける
    constexpr const char* DEBUG_WINDOW_NAME = "Tuning";

}    // namespace

//----------------------------------------------------------------------------
//! すべてのゲームオブジェクトの1フレームぶんの更新と、消す物・作った物の反映
//----------------------------------------------------------------------------
void SceneBase::Update(std::uint64_t deltaTimeMicrosec)
{
    // 同じフレームの中で、ほかのゲームオブジェクトの Update で Destroy された物を動かさないため
    for (ObjectList& objectList : m_gameobjects)
    {
        for (std::unique_ptr<GameObject>& object : objectList)
        {
            if (!object->IsDestroyed())
            {
                object->Update(deltaTimeMicrosec);
            }
        }
    }

    // 作るときの Init と必ず1回ずつ対にするため、m_gameobjects から消す前に Dispose を呼ぶ
    // std::erase_if の条件の関数は消すかどうかを返すだけにするため、Dispose は別のループで呼ぶ
    for (ObjectList& objectList : m_gameobjects)
    {
        for (std::unique_ptr<GameObject>& object : objectList)
        {
            if (object->IsDestroyed())
            {
                object->Dispose();
            }
        }
        std::erase_if(objectList,
            [](const std::unique_ptr<GameObject>& object)
            {
                return object->IsDestroyed();
            });
    }

    // 範囲 for で回している途中の std::vector に要素を足すとイテレータが無効になるため、Update の中で作った物は m_pendingAddObjects に置いておき、すべての Update のあとに移す
    // 作ったフレームのうちに Draw されるように、移すのは Draw の前
    for (std::uint32_t layer = 0; layer < LAYERMAX; ++layer)
    {
        ObjectList& pendingList = m_pendingAddObjects[layer];
        for (std::unique_ptr<GameObject>& object : pendingList)
        {
            m_gameobjects[layer].push_back(std::move(object));
        }
        pendingList.clear();
    }
}

//----------------------------------------------------------------------------
//! すべてのゲームオブジェクトの描画
//----------------------------------------------------------------------------
void SceneBase::Draw(std::uint64_t deltaTimeMicrosec)
{
    // 3D は下書きの画面に描き、最後に自動露出・ブルーム・星空・トーンマップを掛けて画面へ出す
    // シーンごとの文字は、このあと画面へ直接描くため、後処理を通らない
    PostProcess::BeginScene();
    for (ObjectList& objectList : m_gameobjects)
    {
        for (std::unique_ptr<GameObject>& object : objectList)
        {
            object->Draw(deltaTimeMicrosec);
        }
    }
    PostProcess::EndScene(deltaTimeMicrosec);
}

//----------------------------------------------------------------------------
//! すべてのゲームオブジェクトの、調整用の窓への表示
//----------------------------------------------------------------------------
void SceneBase::DrawDebugUI()
{
    // 全員のつまみを1つの窓に並べるため、窓を開く・閉じるのはシーンの1か所だけにし、ゲームオブジェクトはつまみを並べるだけにする
    ImGui::Begin(DEBUG_WINDOW_NAME);
    for (ObjectList& objectList : m_gameobjects)
    {
        for (std::unique_ptr<GameObject>& object : objectList)
        {
            object->DrawDebugUI();
        }
    }
    ImGui::End();

    PostProcess::DrawDebugUI();
}