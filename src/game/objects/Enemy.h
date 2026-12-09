//----------------------------------------------------------------------------
//! @file  Enemy.h
//! @brief 敵のキャラクター Enemy の宣言
//----------------------------------------------------------------------------
#pragma once

#include "Character.h"            // 基底クラス Character
#include "../ai/SightSensor.h"    // 値メンバー m_sightSensor の型 SightSensor

//============================================================================
//! プレイヤーが見つからずに横を通り抜ける相手となる、敵のキャラクター
//============================================================================
class Enemy : public Character
{
public:
    //--------------------------------------------------------------
    //! @name 初期化
    //--------------------------------------------------------------
    //!@{

    //  所有者のシーンを指定した生成
    //! @param [in] owningScene この敵の所有者であるシーン。nullptr は渡さない
    explicit Enemy(SceneBase* owningScene);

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

    //  モデルと、F1 の調整モードのときだけ視界の扇の描画
    //! @param [in] deltaTimeMicrosec 前のフレームからの経過時間（マイクロ秒）。Character::Draw へそのまま渡す
    virtual void Draw(std::uint64_t deltaTimeMicrosec) override;

    //  シーンから消えるときの後片付け
    virtual void Dispose() override;

    //!@}
    //--------------------------------------------------------------
    //! @name 視界
    //--------------------------------------------------------------
    //!@{

private:
    //  上から見た正面の向き
    //! @return 長さ1で、Y が 0 の向き。rot.y が 0 のときは +Z
    Vector3 CalculateForward() const;

    //! 見える距離と角度を、敵の性格ごとに変えるため、敵が1体ずつ持つ
    SightSensor m_sightSensor = {};

    //!@}
};
