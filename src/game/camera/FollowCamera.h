//----------------------------------------------------------------------------
//! @file  FollowCamera.h
//! @brief プレイヤーを後ろ上から映すカメラ FollowCamera の宣言
//----------------------------------------------------------------------------
#pragma once

#include "../../gameobject/gameobject.h"      // 基底クラス GameObject

#include "../../system/CEnvironmentCube.h"    // 値メンバー m_environment の型
#include "../../system/camera.h"              // 値メンバー m_camera の型

//============================================================================
//! プレイヤーを後ろ上から映すカメラ
//! @detail ほかのゲームオブジェクトより先に Draw を呼ぶ必要があるため、レイヤー 0 に入れてください。
//!         映す位置は Update ではなく Draw で決めます。Update はレイヤーの順に呼ばれるため、レイヤー 0 の Update ではプレイヤーが動く前の位置しか読めないからです。
//============================================================================
class FollowCamera : public GameObject
{
public:
    //--------------------------------------------------------------
    //! @name 初期化
    //--------------------------------------------------------------
    //!@{

    //  所有者のシーンを指定した生成
    //! @param [in] owningScene このカメラの所有者であるシーン。nullptr は渡さない
    explicit FollowCamera(SceneBase* owningScene);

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

    //  プレイヤーを映す位置の決定と、GPU への視点の転送
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Draw と同じ形にするための引数
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  シーンから消えるときの後片付け
    virtual void Dispose() override;

    //!@}
    //--------------------------------------------------------------
    //! @name 向きの指定
    //--------------------------------------------------------------
    //!@{

    //  左右の向きの指定。シーンがプレイヤーを出すときに同じ向きを渡し、真後ろから映し始めるために使う
    //! @param [in] yawRad 上から見た左右の向き。0 で +Z を向き、増えると右回り
    void SetYawRad(float yawRad);

    //!@}
    //--------------------------------------------------------------
    //! @name 視点の転送に使う部品
    //--------------------------------------------------------------
    //!@{

private:
    //! ビュー行列とプロジェクション行列の作成と、GPU への転送に使うカメラ
    Camera m_camera = {};

    //! PBR シェーダーへカメラの位置と露出を送る定数バッファ。露出は CEnvironmentCube の既定値のまま使う
    CEnvironmentCube m_environment = {};

    //!@}
    //--------------------------------------------------------------
    //! @name 向き
    //--------------------------------------------------------------
    //!@{

    //! 上から見たカメラの左右の向き（Yaw）。0 で +Z を向き、増えると上から見て右回り。マウスの左右で変わる
    float m_yawRad = 0.0f;

    //! 上下の向き（Pitch）。0 で水平、＋で上を見る。マウスの上下で変わる。最初は 12° 見下ろす。
    //! TODO: TARGET_ARM_LENGTH と一緒に決め直す
    float m_pitchRad = DirectX::XMConvertToRadians(-12.0f);

    //! マウスを1ドット動かしたときに回る角度。左右と上下で同じ値を使う。手首をさっと振る 600 ドットで 90° 回る。
    //! TODO: 画面で触って決め直し、 ImGui のスライダーから変えられるようにする
    float m_mouseSensitivityRadPerDot = DirectX::XMConvertToRadians(0.15f);

    //!@}
};
