//----------------------------------------------------------------------------
//! @file  Character.h
//! @brief プレイヤーと敵の共通の親 Character の宣言
//----------------------------------------------------------------------------
#pragma once

#include "../../gameobject/gameobject.h"    // 基底クラス GameObject

#include <memory>                           // 値メンバー m_renderer の型 std::unique_ptr

class CGmdlMeshRenderer;

//============================================================================
//! プレイヤーと敵に共通する動きと見た目を持たせる、キャラクターの基底クラス
//! @detail Init・Update・Dispose は書かずに、純粋仮想関数のまま残しています。
//!         子クラスで書き忘れた場合は、ビルドエラーになります。
//!         Draw は、モデルを描く処理がプレイヤーと敵で同じため、このクラスで書いています。
//============================================================================
class Character : public GameObject
{
public:
    //--------------------------------------------------------------
    //! @name 初期化
    //--------------------------------------------------------------
    //!@{

    //  所有者のシーンを指定した生成
    //! @param [in] owningScene このキャラクターの所有者であるシーン。nullptr は渡さない
    explicit Character(SceneBase* owningScene);

    //  m_renderer の破棄。CGmdlMeshRenderer の完全な型が必要なため、定義は Character.cpp に置く
    virtual ~Character() override;

    //!@}
    //--------------------------------------------------------------
    //! @name GameObject の継承関数
    //--------------------------------------------------------------
    //!@{

    //  LoadModel で読み込んだモデルの描画
    //! @param  [in] deltaTimeMicrosec (未使用) GameObject::Draw と同じ形にするための引数
    //! @detail LoadModel を呼んでいない場合と、読み込みに失敗した場合は、何も描きません。
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //!@}
    //--------------------------------------------------------------
    //! @name 見た目
    //--------------------------------------------------------------
    //!@{

protected:
    //  Draw で描くモデルの読み込み
    //! @param  [in] modelPath 実行ファイルの作業フォルダからの相対パス。テクスチャはこのファイルの中に入っている
    //! @detail 子クラスの Init で1回呼びます。
    //!         読み込みに失敗した場合は、原因をコンソールに出力し、ゲームを続けます。
    void LoadModel(const char* modelPath);

private:
    //! LoadModel で作った描画用のデータ。LoadModel を呼んでいない場合と、読み込みに失敗した場合は nullptr
    std::unique_ptr<CGmdlMeshRenderer> m_renderer = nullptr;

    //!@}
    //--------------------------------------------------------------
    //! @name 移動
    //--------------------------------------------------------------
    //!@{

protected:
    //  向きと目標の速さを指定した、加速と減速のある位置の移動
    //! @param  [in] direction           移動の向き。長さ1か、止まるときは長さ0
    //! @param  [in] targetSpeedPerSec   速度を近づける先の速さ（メートル毎秒）。0 で止まる
    //! @param  [in] accelerationPerSec2 大きいほど早く目標の速さになる。0 では速度が変わらない
    //! @param  [in] deltaTimeSec        前のフレームからの経過時間（秒）
    //! @detail 速度を目標の速度へ、1秒あたり accelerationPerSec2 ずつ近づけてから、位置を動かします。
    //!         例：加速度 30、1フレーム 1/60 秒では、速度は1フレームに 0.5m/s ずつ変わります。
    //!         止まった状態から目標 3m/s までは 6 フレームです。向きを長さ 0 にすると、6 フレームでちょうど 0 に戻ります。
    void MoveInDirection(const Vector3& direction, float targetSpeedPerSec, float accelerationPerSec2, float deltaTimeSec);

    //  体の左右の角度を、向かせたい向きへ少しずつ回す
    //! @param  [in] direction        向かせたい向き。Y は使わない
    //! @param  [in] turnRatePerFrame 1フレームで差の何割回るか。0 で回らず、1 で一気に向く
    //! @detail 1回呼ぶと、向かせたい角度との差の turnRatePerFrame 倍だけ回ります。
    //!         例：今 0°、向き (1, 0, 0)（90°）、割合 0.4 では 36° になります。長さ 0 の向き（止まっているとき）では回りません。
    void TurnToward(const Vector3& direction, float turnRatePerFrame);

private:
    //! 目標の速度へ少しずつ近づける計算に前のフレームの値が必要なため、フレームをまたいで保存する
    Vector3 m_velocityPerSec = Vector3(0.0f, 0.0f, 0.0f);

    //!@}
};