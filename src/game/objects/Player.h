//----------------------------------------------------------------------------
//! @file  Player.h
//! @brief プレイヤーが操作するキャラクター Player の宣言
//----------------------------------------------------------------------------
#pragma once

#include "Character.h"    // 基底クラス Character

#include <memory>         // 値メンバー m_renderer の型 std::unique_ptr

class CGmdlMeshRenderer;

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

    //  m_renderer の破棄。CGmdlMeshRenderer の完全な型が必要なため、定義は Player.cpp に置く
    virtual ~Player() override;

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
    //--------------------------------------------------------------
    //! @name 見た目
    //--------------------------------------------------------------
    //!@{

private:
    //! playerPBR.gmdl から作った描画用のデータ。読み込みに失敗した場合は nullptr のままで、何も描かない
    std::unique_ptr<CGmdlMeshRenderer> m_renderer = nullptr;

    //!@}
};