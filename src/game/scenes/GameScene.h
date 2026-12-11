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
    //  画面に重ねる文字のフォントを読み込む
    void InitTextWriters();

    //  作品の名前と、始め方の案内を描く
    void DrawTitleText();

    //  敵がプレイヤーを見つけている間、敵の頭の上に印を描く
    void DrawDetectedMark();

    //  失敗のあとに、ステージの絵を暗くして、上に重ねる文字を読みやすくする
    void DarkenScreen();

    //  失敗したことと、次に押すキーを、暗くした画面の上に描く
    void DrawGameOverText();

    //! 見出しを描く。1つの DirectWrite に設定できる文字の大きさは1つだけのため、大きさごとに分ける
    DirectWrite m_largeTextWriter;

    //! 見出しの下に出す案内を描く
    DirectWrite m_smallTextWriter;

    //! 敵の頭の上の印を描く。印だけ色が違うため、ほかの文字とは分ける
    DirectWrite m_detectedMarkWriter;

    //! 失敗の見出しを描く。見出しだけ赤くするため、タイトルの見出しとは分ける
    DirectWrite m_gameOverTextWriter;
};