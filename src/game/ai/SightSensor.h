//----------------------------------------------------------------------------
//! @file  SightSensor.h
//! @brief 敵の視界 SightSensor の宣言
//----------------------------------------------------------------------------
#pragma once

#include "../../system/CommonTypes.h"    // 引数の型 Vector3 と、角度の初期値に使う DirectX::XMConvertToRadians

#include <vector>                        // 引数 boxColliders の型 std::vector

struct BoxCollider;

//============================================================================
//! 近い距離と遠い距離の2つの距離と、正面からの角度で表す視界
//! @detail 見ている者の位置と向き、見る相手の位置、視線をさえぎる箱は、UpdateTargetVisibility と DrawViewFan の引数で渡されます。見ている者と見る相手とステージのクラスを include せずに済むため、どのキャラクターにも持たせられます。
//!         角度は、正面から片側への角度で持ちます。左右に 45° ずつ見える場合は 45° で、視界全体は 90° です。
//!         見る相手のいる範囲は UpdateTargetVisibility の呼び出しごとに保存され、次に呼ばれるまで GetTargetVisibility と DrawViewFan で同じ結果が使われます。
//!         範囲に応じて怪しむか見つけるかは、このクラスの外で決めます。
//============================================================================
class SightSensor
{
public:
    //--------------------------------------------------------------
    //! @name 判定
    //--------------------------------------------------------------
    //!@{

    //--------------------------------------------------------------
    //! 見る相手が、視界のどの範囲にいるか
    //--------------------------------------------------------------
    enum class TargetVisibility
    {
        OutOfSight,     //!< 正面からの角度の外側か、遠い距離より遠いか、視線が箱でさえぎられている
        InFarSight,     //!< 角度の内側で、近い距離より遠く、遠い距離以内
        InNearSight,    //!< 角度の内側で、近い距離以内
    };

    //  見る相手が視界のどの範囲にいるかの判定と、判定の結果の保存
    //! @param  [in] eyePosition    見ている者の目の位置
    //! @param  [in] forward        見ている者の正面の向き。Y は使わない。長さは1でなくてもよく、長さ 0 では +Z を正面として判定する
    //! @param  [in] targetPosition 見る相手の、視線を向ける位置
    //! @param  [in] boxColliders   視線をさえぎるかを調べる箱。m_isOpaque が false の箱は調べない
    //! @detail 距離と角度は、高さを比べず、上から見た X と Z だけで判定します。見ている者と同じ位置にいる相手は InNearSight です。
    //!         距離と角度の範囲の中にいる場合だけ、目から相手への線分が箱の中を通るかを調べ、1つでも通る場合は OutOfSight です。
    //!         例：箱が無く、見ている者が (0, 0, 0) で +X を向き、近い距離 20m・遠い距離 50m・片側 45° の場合、(10, 0, 2) の相手は InNearSight、(30, 0, 5) の相手は InFarSight、(0, 0, 6) の真横の相手と (60, 0, 0) の遠い相手は OutOfSight です。
    void UpdateTargetVisibility(const Vector3& eyePosition, const Vector3& forward, const Vector3& targetPosition, const std::vector<BoxCollider>& boxColliders);

    //!@}
    //--------------------------------------------------------------
    //! @name 取得
    //--------------------------------------------------------------
    //!@{

    //  直前の UpdateTargetVisibility で判定された、見る相手のいる範囲
    //! @return UpdateTargetVisibility を1回も呼んでいない場合は OutOfSight
    TargetVisibility GetTargetVisibility() const;

    //!@}
    //--------------------------------------------------------------
    //! @name 描画
    //--------------------------------------------------------------
    //!@{

    //  視界の範囲を表す、床に沿った扇の線の描画
    //! @param  [in] viewerPosition 見ている者の足元の位置。扇はこの高さより少し上に描く
    //! @param  [in] forward        見ている者の正面の向き。Y は使わない。長さは1でなくてもよく、長さ 0 では +Z の向きに描く
    //! @detail LineDrawerInit を、先に1回呼んでおく必要があります。
    //!         遠い距離までの扇の中に、近い距離の弧を描きます。線の色は直前の UpdateTargetVisibility の結果で変わり、OutOfSight は黄色、InFarSight はオレンジ、InNearSight は赤です。
    void DrawViewFan(const Vector3& viewerPosition, const Vector3& forward) const;

    //!@}
    //--------------------------------------------------------------
    //! @name 視界の広さ
    //--------------------------------------------------------------
    //!@{

private:
    //! これ以内の相手を近い範囲の扱いにする距離。0 より大きく、m_farViewDistance 以下にする。20m は仮の値
    float m_nearViewDistance = 20.0f;

    //! これより遠い相手は視界の外の扱いにする距離。m_nearViewDistance 以上にする。50m は仮の値
    float m_farViewDistance = 50.0f;

    //! 正面から片側への角度。45° は仮の値で、敵の性格ごとに変える
    float m_halfViewAngleRad = DirectX::XMConvertToRadians(45.0f);

    //!@}
    //--------------------------------------------------------------
    //! @name 判定の結果
    //--------------------------------------------------------------
    //!@{

    //! 判定する前は、見る相手が視界の外にいる扱い
    TargetVisibility m_targetVisibility = TargetVisibility::OutOfSight;

    //!@}
};
