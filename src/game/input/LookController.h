//----------------------------------------------------------------------------
//! @file  LookController.h
//! @brief マウスの動きで見る向きを変えるためのクラス LookController の宣言
//----------------------------------------------------------------------------
#pragma once

#include "../../gameobject/gameobject.h"    // 基底クラス GameObject

//============================================================================
//! マウスの動きで変わる見る向き（Yaw・Pitch）を、カメラとプレイヤーで共通に使うためのクラス
//! @detail UE の Controller の、向き（Control Rotation）の部分だけを取り出したクラスです。
//!         カメラの映す位置と、プレイヤーの歩く向きは、このクラスの向きから計算されます。
//!         向きをカメラから切り離したのは、Player で FollowCamera の型を使わずに向きを読めるようにするためです。
//!         Player の Update でこのフレームのマウスを反映した向きが読まれるよう、Player より先に Update が呼ばれるレイヤー 0 に入れてください。
//============================================================================
class LookController : public GameObject
{
public:
    //--------------------------------------------------------------
    //! @name 初期化
    //--------------------------------------------------------------
    //!@{

    //  所有者のシーンを指定した生成
    //! @param [in] owningScene このオブジェクトの所有者であるシーン。nullptr は渡さない
    explicit LookController(SceneBase* owningScene);

    //!@}
    //--------------------------------------------------------------
    //! @name GameObject の継承関数
    //--------------------------------------------------------------
    //!@{

    //  シーンに入ったときの準備。GameObject で = 0 のため書くが、準備するものは無い
    virtual void Init() override;

    //  マウスの動いた量からの向きの更新
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Update と同じ形にするための引数
    virtual void Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  見た目が無いため何も描かない。GameObject で = 0 のため書く
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Draw と同じ形にするための引数
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  シーンから消えるときの後片付け。GameObject で = 0 のため書くが、解放するものは無い
    virtual void Dispose() override;

    //!@}
    //--------------------------------------------------------------
    //! @name 向きの指定と読み取り
    //--------------------------------------------------------------
    //!@{

    //  左右の向きの指定。プレイヤーを出すときにシーンで同じ向きを渡し、カメラが真後ろから映し始めるようにするために使う
    //! @param [in] yawRad 上から見た左右の向き。0 で +Z を向き、増えると右回り
    void SetYawRad(float yawRad);

    //  左右の向き（Yaw）の読み取り
    //! @return 上から見た左右の向き。0 で +Z を向き、増えると右回り
    float GetYawRad() const;

    //  上下の向き（Pitch）の読み取り
    //! @return 0 で水平、＋で上を見る。-89°〜89° の範囲
    float GetPitchRad() const;

    //!@}
    //--------------------------------------------------------------
    //! @name 向き
    //--------------------------------------------------------------
    //!@{

private:
    //! 上から見た左右の向き（Yaw）。0 で +Z を向き、増えると上から見て右回り。マウスの左右で変わる
    float m_yawRad = 0.0f;

    //! 上下の向き（Pitch）。0 で水平、＋で上を見る。マウスの上下で変わる。最初は 12° 見下ろす
    //! 12° は、FollowCamera の TARGET_ARM_LENGTH が 4.0 のときに、画面の中央にプレイヤーの約 7.5m 先の床が映る角度
    float m_pitchRad = DirectX::XMConvertToRadians(-12.0f);

    //! マウスを1ドット動かしたときに回る角度。左右と上下で同じ値を使う。手首をさっと振る 600 ドットで 90° 回る
    //! TODO: 画面で触って決め直し、ImGui のスライダーから変えられるようにする
    float m_mouseSensitivityRadPerDot = DirectX::XMConvertToRadians(0.15f);

    //!@}
};
