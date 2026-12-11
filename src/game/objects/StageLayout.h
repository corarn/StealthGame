//----------------------------------------------------------------------------
//! @file  StageLayout.h
//! @brief stage.json から読んだステージの配置 StageLayout の宣言
//----------------------------------------------------------------------------
#pragma once

#include "../../gameobject/gameobject.h"    // 基底クラス GameObject
#include "BoxCollider.h"                    // 値メンバー m_boxColliders の要素の型 BoxCollider

#include <vector>                           // 値メンバー m_boxColliders の型 std::vector

//============================================================================
//! stage.json から読んだ、ステージの配置
//! @detail stage.json は Init で1回だけ読みます。
//!         配置が必要な物は、シーンからこのオブジェクトを探して読んでください。
//!         今読んでいるのは、当たり判定の箱（colliders）と、ゴールの箱（extraction）です。
//!         カメラより後に Draw が呼ばれるよう、レイヤー 1 以降に入れてください。箱の枠の線を、カメラの視点で描くためです。
//============================================================================
class StageLayout : public GameObject
{
public:
    //--------------------------------------------------------------
    //! @name 初期化
    //--------------------------------------------------------------
    //!@{

    //  所有者のシーンを指定した生成
    //! @param [in] owningScene このオブジェクトの所有者であるシーン。nullptr は渡さない
    explicit StageLayout(SceneBase* owningScene);

    //!@}
    //--------------------------------------------------------------
    //! @name GameObject の継承関数
    //--------------------------------------------------------------
    //!@{

    //  stage.json の読み込み。読めなかった場合は、理由をコンソールに出し、箱が1つも無いまま続ける
    virtual void Init() override;

    //  配置は動かないため何もしない。GameObject で = 0 のため書く
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Update と同じ形にするための引数
    virtual void Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  ゴールの枠はいつも描き、F1 の調整モードのときだけ、当たり判定の箱の枠も描く
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Draw と同じ形にするための引数
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  シーンから消えるときの後片付け。GameObject で = 0 のため書くが、解放するものは無い
    virtual void Dispose() override;

    //!@}
    //--------------------------------------------------------------
    //! @name 取得
    //--------------------------------------------------------------
    //!@{

    //  stage.json の colliders に書かれた、当たり判定の箱の一覧
    //! @return stage.json の並び順のまま。読めなかった場合は空
    const std::vector<BoxCollider>& GetBoxColliders() const;

    //!@}
    //--------------------------------------------------------------
    //! @name 当たり判定の箱
    //--------------------------------------------------------------
    //!@{

private:
    //! Init で stage.json から読み、そのあとは変わらない
    std::vector<BoxCollider> m_boxColliders = {};

    //!@}
    //--------------------------------------------------------------
    //! @name ゴールの箱
    //--------------------------------------------------------------
    //!@{

    //! stage.json の extraction に書かれた、ゴールの範囲
    //! 当たり判定には使わないが、枠を描く関数を当たり判定の箱と共通にするため、同じ型で持つ
    BoxCollider m_goalBox = {};

    //! stage.json から m_goalBox を読めたか。読めなかったときは、ゴールの枠を描かない
    bool m_hasGoalBox = false;

    //!@}
};
