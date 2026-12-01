//----------------------------------------------------------------------------
//! @file   GameScene.h
//! @brief  ゲーム本編のシーン
//----------------------------------------------------------------------------
#pragma once

#include "../../system/IScene.h"    // 基底クラス SceneBase

//============================================================================
//! ゲーム本編のシーン
//! @detail SceneBase を継承して、ゲームオブジェクトのコンテナ m_gameobjects を使います。
//============================================================================
class GameScene : public SceneBase
{
public:
    //--------------------------------------------------------------
    //! @name SceneBase の継承関数
    //--------------------------------------------------------------
    //!@{

    //  シーン内の状態を1フレームぶん進める
    //! @param [in] deltaTimeMicrosec (未使用) IScene::update と同じ形にするための引数
    virtual void update([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  ゲームオブジェクトを描画する
    //! @param [in] deltaTimeMicrosec (未使用) IScene::draw と同じ形にするための引数
    virtual void draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  シーンに切り替えたときの準備
    virtual void init() override;

    //  シーンを抜けるときのリソースの解放
    virtual void dispose() override;

    //!@}
};