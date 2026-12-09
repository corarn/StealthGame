//----------------------------------------------------------------------------
//! @file  SightSensor.cpp
//! @brief 敵の視界 SightSensor の実装
//----------------------------------------------------------------------------
#include "SightSensor.h"

#include <cmath>      // std::atan2・std::sin・std::cos
#include <cstdint>    // std::int32_t

#include "../../system/LineDrawer.h"    // LineDrawerDraw・SetLineWidth

namespace
{
    //============================================================================
    //! @name 視界の扇の見た目
    //============================================================================
    //!@{

    //! 床と同じ高さに描くと、床の面と線が重なって線がちらつくため、床から上げる高さ。5cm は、床に描いた線として見える低さの仮の値
    constexpr float FAN_HEIGHT_ABOVE_FLOOR = 0.05f;

    //! 弧を分ける直線の数。左右 45° ずつの弧を16本に分けると1本は約 5.6° で、12m 先でも弧と直線のずれは約 1.4cm
    constexpr std::int32_t ARC_SEGMENT_COUNT = 16;

    //! SetLineWidth に渡す太さ。画面の上での太さではないため、カメラから遠い線ほど細く見える。0.05 は仮の値
    constexpr float LINE_WIDTH = 0.05f;

    //! 見つかる範囲の警告として目立つ黄色
    constexpr Color FAN_COLOR = Color(1.0f, 0.85f, 0.0f, 1.0f);

    //!@}

    //----------------------------------------------------------------------------
    //! 中心から、上から見た角度の向きへ半径だけ進んだ、弧の上の点
    //! @param  [in] center 弧の中心
    //! @param  [in] yawRad 上から見た角度。0 で +Z、増えると +X の側へ回る
    //! @param  [in] radius 弧の半径
    //! @return 弧の上の点。高さは center と同じ
    //! @detail 例：中心 (0, 0, 0)、角度 90°、半径 12 では (12, 0, 0) です。
    //----------------------------------------------------------------------------
    Vector3 CalculateArcPoint(const Vector3& center, float yawRad, float radius)
    {
        return Vector3(center.x + std::sin(yawRad) * radius, center.y, center.z + std::cos(yawRad) * radius);
    }

    //----------------------------------------------------------------------------
    //! 扇の色での、2点を結ぶ線の描画
    //! @param  [in] start ワールド座標の始点
    //! @param  [in] end   ワールド座標の終点。start と同じ点は渡さない
    //! @detail LineDrawerDraw の引数は「始点・長さ1の向き・長さ」の形のため、2点をその形に直してから描きます。
    //----------------------------------------------------------------------------
    void DrawFanLine(const Vector3& start, const Vector3& end)
    {
        Vector3 direction = end - start;
        const float length = direction.Length();

        direction.Normalize();
        LineDrawerDraw(length, start, direction, FAN_COLOR);
    }

}    // namespace

//----------------------------------------------------------------------------
//! 視界の範囲を表す、床に沿った扇の線の描画
//----------------------------------------------------------------------------
void SightSensor::DrawViewFan(const Vector3& viewerPosition, const Vector3& forward) const
{
    // 正面の向きを角度に直すと、扇の端と弧の点を、角度の足し算と引き算だけで求められる
    const float facingYawRad = std::atan2(forward.x, forward.z);
    const float leftEdgeYawRad = facingYawRad - m_halfViewAngleRad;
    const float rightEdgeYawRad = facingYawRad + m_halfViewAngleRad;
    const float arcStepRad = (rightEdgeYawRad - leftEdgeYawRad) / static_cast<float>(ARC_SEGMENT_COUNT);
    const Vector3 center = Vector3(viewerPosition.x, viewerPosition.y + FAN_HEIGHT_ABOVE_FLOOR, viewerPosition.z);

    // 線の太さは、ほかの線の描画で変えられている場合があるため、描くたびに設定する
    SetLineWidth(LINE_WIDTH);

    // 1本目は中心から左端への辺。そのあと弧の点を左端から右端へ順につなぎ、最後に右端から中心へ戻る辺で扇を閉じる
    Vector3 previousPoint = center;

    for (std::int32_t i = 0; i <= ARC_SEGMENT_COUNT; ++i)
    {
        const Vector3 arcPoint = CalculateArcPoint(center, leftEdgeYawRad + arcStepRad * static_cast<float>(i), m_viewDistance);

        DrawFanLine(previousPoint, arcPoint);
        previousPoint = arcPoint;
    }

    DrawFanLine(previousPoint, center);
}
