//----------------------------------------------------------------------------
//! @file  GameScene.h
//! @brief ゲーム本編のシーン GameScene の宣言
//----------------------------------------------------------------------------
#pragma once

#include "../../system/IScene.h"    // 基底クラス SceneBase

//============================================================================
//! プレイヤー・敵・ステージのゲームオブジェクトを持つ、ゲーム本編のシーン
//! @detail SceneBase を継承して、ゲームオブジェクトのコンテナ m_gameobjects を使います。
//============================================================================
class GameScene : public SceneBase
{
public:
    //--------------------------------------------------------------
    //! @name SceneBase の継承関数
    //--------------------------------------------------------------
    //!@{

    //  シーンに切り替えたときの準備
    virtual void Init() override;

    //  1フレームぶんのシーン内の状態の更新
    //! @param [in] deltaTimeMicrosec (未使用) IScene::Update と同じ形にするための引数
    virtual void Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  ゲームオブジェクトの描画
    //! @param [in] deltaTimeMicrosec (未使用) IScene::Draw と同じ形にするための引数
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  シーンを抜けるときのリソースの解放
    virtual void Dispose() override;

    //!@}
};