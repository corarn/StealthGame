//----------------------------------------------------------------------------
//! @file  DirectionalLight.h
//! @brief ステージ全体を同じ向きから照らす光 DirectionalLight の宣言
//----------------------------------------------------------------------------
#pragma once

#include "../../gameobject/gameobject.h"    // 基底クラス GameObject

#include "../../system/renderer.h"          // 値メンバー m_light の型 LIGHT

//============================================================================
//! ステージ全体を同じ向きから照らす光
//! @detail ほかのゲームオブジェクトより先に Draw を呼ぶ必要があるため、レイヤー 0 に入れてください。
//!         光の値は変わりませんが、毎フレーム Draw で GPU へ送ります。
//!         GPU へ送る処理を、Draw の中だけに書く分け方にそろえるためです。
//============================================================================
class DirectionalLight : public GameObject
{
public:
    //--------------------------------------------------------------
    //! @name 初期化
    //--------------------------------------------------------------
    //!@{

    //  所有者のシーンを指定した生成
    //! @param [in] owningScene この光の所有者であるシーン。nullptr は渡さない
    explicit DirectionalLight(SceneBase* owningScene);

    //!@}
    //--------------------------------------------------------------
    //! @name GameObject の継承関数
    //--------------------------------------------------------------
    //!@{

    //  シーンに入ったときの準備
    virtual void Init() override;

    //  1フレームぶんの状態の更新
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Update と同じ形にするための引数
    virtual void Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  GPU への光の転送
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Draw と同じ形にするための引数
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  シーンから消えるときの後片付け
    virtual void Dispose() override;

    //!@}
    //--------------------------------------------------------------
    //! @name GPU へ送る光の値
    //--------------------------------------------------------------
    //!@{

private:
    //! Init で決めた光の向き・色・環境光
    LIGHT m_light = {};

    //!@}
};
