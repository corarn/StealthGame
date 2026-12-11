//----------------------------------------------------------------------------
//! @file  GameScene.h
//! @brief ゲーム本編のシーン GameScene の宣言
//----------------------------------------------------------------------------
#pragma once

#include "../../system/IScene.h"    // 基底クラス SceneBase
#include "../../system/DirectWrite.h"    // 値メンバーの型 DirectWrite

//============================================================================
//! プレイヤー・敵・ステージのゲームオブジェクトを持つ、ゲーム本編のシーン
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

    //  1フレームぶんの、シーン内の状態の更新
    //! @param [in] deltaTimeMicrosec 前のフレームからの経過時間（マイクロ秒）
    virtual void Update(std::uint64_t deltaTimeMicrosec) override;

    //  ゲームオブジェクトの描画
    //! @param [in] deltaTimeMicrosec 前のフレームからの経過時間（マイクロ秒）
    virtual void Draw(std::uint64_t deltaTimeMicrosec) override;

    //  シーンを抜けるときのリソースの解放
    virtual void Dispose() override;

    //!@}

private:
    //  タイトルの文字のフォントを読み込む
    void InitTitleText();

    //  作品の名前と、始め方の案内を描く
    void DrawTitleText();

    //! 作品の名前を描く。始め方の案内と文字の大きさが違うため、別に持つ
    DirectWrite m_titleNameWriter;

    //! 始め方の案内を描く
    DirectWrite m_startPromptWriter;
};