//----------------------------------------------------------------------------
//! @file  Player.h
//! @brief プレイヤーが操作するキャラクター Player の宣言
//----------------------------------------------------------------------------
#pragma once

#include "Character.h"    // 基底クラス Character

//============================================================================
//! プレイヤーが操作するキャラクター
//============================================================================
class Player : public Character
{
public:
    //--------------------------------------------------------------
    //! @name 初期化
    //--------------------------------------------------------------
    //!@{

    //  所有者のシーンを指定した生成
    //! @param [in] owningScene このプレイヤーの所有者であるシーン。nullptr は渡さない
    explicit Player(SceneBase* owningScene);

    //!@}
    //--------------------------------------------------------------
    //! @name Character の継承関数
    //--------------------------------------------------------------
    //!@{

    //  シーンに入ったときの準備
    virtual void Init() override;

    //  1フレームぶんの状態の更新
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Update と同じ形にするための引数
    virtual void Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  プレイヤーの描画
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Draw と同じ形にするための引数
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  シーンから消えるときの後片付け
    virtual void Dispose() override;

    //!@}
};