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

    //! 見る相手が視界の外側にいるときの色。見つかる範囲の警告として目立つ黄色
    constexpr Color FAN_COLOR = Color(1.0f, 0.85f, 0.0f, 1.0f);

    //! 見る相手が視界の内側にいるときの色。黄色との違いが一目でわかる赤
    constexpr Color TARGET_VISIBLE_FAN_COLOR = Color(1.0f, 0.0f, 0.0f, 1.0f);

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
    //! 2点を結ぶ線の描画
    //! @param  [in] start ワールド座標の始点
    //! @param  [in] end   ワールド座標の終点。start と同じ点は渡さない
    //! @param  [in] color FAN_COLOR か TARGET_VISIBLE_FAN_COLOR
    //! @detail LineDrawerDraw の引数は「始点・長さ1の向き・長さ」の形のため、2点をその形に直してから描きます。
    //----------------------------------------------------------------------------
    void DrawFanLine(const Vector3& start, const Vector3& end, const Color& color)
    {
        Vector3 direction = end - start;
        const float length = direction.Length();

        direction.Normalize();
        LineDrawerDraw(length, start, direction, color);
    }

}    // namespace

//----------------------------------------------------------------------------
//! 見る相手が、視界の距離と角度の内側にいるかの判定と、判定の結果の保存
//----------------------------------------------------------------------------
void SightSensor::UpdateTargetVisibility(const Vector3& viewerPosition, const Vector3& forward, const Vector3& targetPosition)
{
    // 高さを比べないため、相手への向きの Y を 0 にする。段差の上の相手も、同じ床の上の相手と同じ距離と角度で判定される
    Vector3 toTarget = Vector3(targetPosition.x - viewerPosition.x, 0.0f, targetPosition.z - viewerPosition.z);
    const float distanceSquared = toTarget.LengthSquared();

    // 平方根の計算を省くため、距離は2乗どうしで比べる
    if (distanceSquared > m_viewDistance * m_viewDistance)
    {
        m_isTargetVisible = false;
        return;
    }

    // 同じ位置にいる相手には向きを作れず、Normalize で長さ1にできないため、角度を調べずに見えている扱いにする
    if (distanceSquared <= 0.0f)
    {
        m_isTargetVisible = true;
        return;
    }

    // 扇と同じ角度から正面の向きを作り直すと、長さ1になり、長さ 0 の forward でも扇と同じ +Z を正面として判定される
    const float facingYawRad = std::atan2(forward.x, forward.z);
    const Vector3 flatForward = Vector3(std::sin(facingYawRad), 0.0f, std::cos(facingYawRad));

    // 長さ1どうしの内積は、2つの向きのなす角の cos になる。cos は角が大きいほど小さいため、片側の角度の cos 以上なら正面から片側の角度の内側にいる
    toTarget.Normalize();
    m_isTargetVisible = flatForward.Dot(toTarget) >= std::cos(m_halfViewAngleRad);
}

//----------------------------------------------------------------------------
//! 直前の UpdateTargetVisibility で、見る相手が視界の内側にいたか
//----------------------------------------------------------------------------
bool SightSensor::IsTargetVisible() const
{
    return m_isTargetVisible;
}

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
    const Color color = m_isTargetVisible ? TARGET_VISIBLE_FAN_COLOR : FAN_COLOR;

    // 線の太さは、ほかの線の描画で変えられている場合があるため、描くたびに設定する
    SetLineWidth(LINE_WIDTH);

    // 1本目は中心から左端への辺。そのあと弧の点を左端から右端へ順につなぎ、最後に右端から中心へ戻る辺で扇を閉じる
    Vector3 previousPoint = center;

    for (std::int32_t i = 0; i <= ARC_SEGMENT_COUNT; ++i)
    {
        const Vector3 arcPoint = CalculateArcPoint(center, leftEdgeYawRad + arcStepRad * static_cast<float>(i), m_viewDistance);

        DrawFanLine(previousPoint, arcPoint, color);
        previousPoint = arcPoint;
    }

    DrawFanLine(previousPoint, center, color);
}
