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
//!         映す位置は、Update ではなく Draw で決めます。
//!         Update はレイヤーの順に呼ばれるため、レイヤー 0 の Update では、プレイヤーが動く前の位置しか読めません。
//!         映す向きは LookController から読みます。
//!         プレイヤーも同じ向きで歩くため、向きは FollowCamera ではなく LookController に置きます。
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

    //  何もしない。映す位置は Draw で決める
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Update と同じ形にするための引数
    virtual void Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  プレイヤーを映す位置の決定と、GPU への視点の転送
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Draw と同じ形にするための引数
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  シーンから消えるときの後片付け
    virtual void Dispose() override;

    //!@}
    //--------------------------------------------------------------
    //! @name 取得
    //--------------------------------------------------------------
    //!@{

    //  ワールド座標の位置が、画面のどのピクセルに映るか
    //! @param  [in]  worldPosition    画面に映る位置を求めたい点（ワールド座標）
    //! @param  [out] screenPositionPx 画面の左上を (0, 0) とした位置（ピクセル）。false のときは書き込まない
    //! @retval true  点がカメラの前にある。画面の外の位置になることもある
    //! @retval false 点がカメラの後ろか真横にあり、画面に映らない
    //! @detail 同じフレームの Draw で作った行列を使うため、Draw より後に呼んでください。
    bool ProjectToScreen(const Vector3& worldPosition, Vector2* screenPositionPx) const;

    //!@}
    //--------------------------------------------------------------
    //! @name 視点の転送に使う部品
    //--------------------------------------------------------------
    //!@{

private:
    //! ビュー行列とプロジェクション行列の作成と、GPU への転送に使うカメラ
    Camera m_camera = {};

    //! カメラの位置と露出を PBR シェーダーへ送るための定数バッファ。露出は CEnvironmentCube の既定値のまま使う
    CEnvironmentCube m_environment = {};

    //!@}
};
