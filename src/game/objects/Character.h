//----------------------------------------------------------------------------
//! @file  Character.h
//! @brief プレイヤーと敵の共通の親 Character の宣言
//----------------------------------------------------------------------------
#pragma once

#include "../../gameobject/gameobject.h"    // 基底クラス GameObject

//============================================================================
//! プレイヤーと敵に共通する動きを持たせる、キャラクターの基底クラス
//! @detail 4つの継承関数は書かずに純粋仮想関数のまま残しています。子クラスで書き忘れた場合はビルドエラーになります。
//============================================================================
class Character : public GameObject
{
public:
    //  所有者のシーンを指定した生成
    //! @param [in] owningScene このキャラクターの所有者であるシーン。nullptr は渡さない
    explicit Character(SceneBase* owningScene);

protected:
    //  向きと速さを指定した位置の移動
    //! @param [in] direction    移動の向き。長さ1か、止まるときは長さ0
    //! @param [in] speedPerSec  1秒あたりに進む距離（メートル）
    //! @param [in] deltaTimeSec 前のフレームからの経過時間（秒）
    void MoveInDirection(const Vector3& direction, float speedPerSec, float deltaTimeSec);

    //  向かせたい向きへの、体の左右の角度の補間
    //! @detail 1回呼ぶと、向かせたい角度との差の turnRatePerFrame 倍だけ回る（GM11 9/7 の 9-1 と同じ補間）。
    //!         例：今 0°、向き (1, 0, 0)（90°）、割合 0.4 → 36° になる。長さ 0 の向き（止まっているとき）では回らない
    //! @param [in] direction        向かせたい向き。Y は使わない
    //! @param [in] turnRatePerFrame 1フレームで差の何割回るか。0 で回らず、1 で一気に向く
    void TurnToward(const Vector3& direction, float turnRatePerFrame);
};