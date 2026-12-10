//----------------------------------------------------------------------------
//! @file  SightSensor.cpp
//! @brief 敵の視界 SightSensor の実装
//----------------------------------------------------------------------------
#include "SightSensor.h"

#include <cmath>
#include <cstdint>

#include "../../system/LineDrawer.h"
#include "../collision/Collision.h"
#include "../objects/BoxCollider.h"

namespace
{
    //============================================================================
    //! @name 視界の扇の見た目
    //============================================================================
    //!@{

    //! 床から線を上げる高さ。床と同じ高さに描くと、床の面と線が重なって線がちらつく
    //! 5cm は、床に描いた線として見える低さの仮の値
    constexpr float FAN_HEIGHT_ABOVE_FLOOR = 0.05f;

    //! 1つの弧を分ける直線の数。左右 45° ずつの弧を16本に分けると、1本は約 5.6° になる
    //! 50m 先でも、弧と直線のずれは約 6cm
    constexpr std::int32_t ARC_SEGMENT_COUNT = 16;

    //! SetLineWidth に渡す太さ。画面の上での太さではないため、カメラから遠い線ほど細く見える。0.05 は仮の値
    constexpr float LINE_WIDTH = 0.05f;

    //! 見る相手が視界の外にいるときの色。見つかる範囲の警告として目立つ黄色
    constexpr Color OUT_OF_SIGHT_FAN_COLOR = Color(1.0f, 0.85f, 0.0f, 1.0f);

    //! 見る相手が遠い範囲にいるときの色。黄色と赤の間で、近い範囲より危なくないことが伝わるオレンジ
    constexpr Color FAR_SIGHT_FAN_COLOR = Color(1.0f, 0.45f, 0.0f, 1.0f);

    //! 見る相手が近い範囲にいるときの色。黄色とオレンジとの違いが一目でわかる赤
    constexpr Color NEAR_SIGHT_FAN_COLOR = Color(1.0f, 0.0f, 0.0f, 1.0f);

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
        return Vector3(
            center.x + std::sin(yawRad) * radius,
            center.y,
            center.z + std::cos(yawRad) * radius
        );
    }

    //----------------------------------------------------------------------------
    //! 2点を結ぶ線の描画
    //! @param  [in] start ワールド座標の始点
    //! @param  [in] end   ワールド座標の終点。start と同じ点は渡さない
    //! @param  [in] color SelectFanColor で選ばれた色
    //! @detail 2点を、始点と長さ1の向きと長さに直してから描きます。LineDrawerDraw の引数が、始点と向きと長さのためです。
    //----------------------------------------------------------------------------
    void DrawFanLine(const Vector3& start, const Vector3& end, const Color& color)
    {
        Vector3 direction = end - start;
        const float length = direction.Length();

        direction.Normalize();
        LineDrawerDraw(length, start, direction, color);
    }

    //----------------------------------------------------------------------------
    //! 左端から右端までの弧を、ARC_SEGMENT_COUNT 本の直線でつないだ線の描画
    //! @param  [in] center          弧の中心
    //! @param  [in] leftEdgeYawRad  左端の角度。CalculateArcPoint の yawRad と同じ決まり
    //! @param  [in] rightEdgeYawRad 右端の角度。leftEdgeYawRad より大きい値を渡す
    //! @param  [in] radius          弧の半径。0 より大きい値を渡す
    //! @param  [in] color           SelectFanColor で選ばれた色
    //----------------------------------------------------------------------------
    void DrawArc(const Vector3& center, float leftEdgeYawRad, float rightEdgeYawRad, float radius, const Color& color)
    {
        const float arcStepRad = (rightEdgeYawRad - leftEdgeYawRad) / static_cast<float>(ARC_SEGMENT_COUNT);
        Vector3 previousPoint  = CalculateArcPoint(center, leftEdgeYawRad, radius);

        for (std::int32_t i = 1; i <= ARC_SEGMENT_COUNT; ++i)
        {
            const Vector3 arcPoint = CalculateArcPoint(
                center,
                leftEdgeYawRad + arcStepRad * static_cast<float>(i),
                radius
            );

            DrawFanLine(previousPoint, arcPoint, color);
            previousPoint = arcPoint;
        }
    }

    //----------------------------------------------------------------------------
    //! 見る相手のいる範囲に対応する、扇の色
    //! @param  [in] visibility 直前の UpdateTargetVisibility で判定された範囲
    //! @return OUT_OF_SIGHT_FAN_COLOR・FAR_SIGHT_FAN_COLOR・NEAR_SIGHT_FAN_COLOR のどれか
    //----------------------------------------------------------------------------
    Color SelectFanColor(SightSensor::TargetVisibility visibility)
    {
        Color fanColor = OUT_OF_SIGHT_FAN_COLOR;
        switch (visibility)
        {
        case SightSensor::TargetVisibility::OutOfSight:
            fanColor = OUT_OF_SIGHT_FAN_COLOR;
            break;
        case SightSensor::TargetVisibility::InFarSight:
            fanColor = FAR_SIGHT_FAN_COLOR;
            break;
        case SightSensor::TargetVisibility::InNearSight:
            fanColor = NEAR_SIGHT_FAN_COLOR;
            break;
        }
        return fanColor;
    }

}    // namespace

//----------------------------------------------------------------------------
//! 見る相手が視界のどの範囲にいるかを判定して保存する
//----------------------------------------------------------------------------
void SightSensor::UpdateTargetVisibility(const Vector3& eyePosition, const Vector3& forward, const Vector3& targetPosition, const std::vector<BoxCollider>& boxColliders)
{
    // 高さを比べないため、相手への向きの Y を 0 にする。段差の上の相手も、同じ床の上の相手と同じ距離と角度で判定される
    Vector3 toTarget = Vector3(
        targetPosition.x - eyePosition.x,
        0.0f,
        targetPosition.z - eyePosition.z
    );
    const float distanceSquared = toTarget.LengthSquared();

    // 平方根の計算を省くため、距離は2乗どうしで比べる
    if (distanceSquared > m_farViewDistance * m_farViewDistance)
    {
        m_targetVisibility = TargetVisibility::OutOfSight;
        return;
    }

    // 同じ位置にいる相手への向きは長さ 0 で、Normalize できない。角度を調べずに近い範囲の扱いにする
    if (distanceSquared <= 0.0f)
    {
        m_targetVisibility = TargetVisibility::InNearSight;
        return;
    }

    // 正面の向きは、扇と同じ atan2 の角度から作り直す。長さ 0 の forward でも、扇と同じ +Z が正面になるため
    const float facingYawRad  = std::atan2(forward.x, forward.z);
    const Vector3 flatForward = Vector3(std::sin(facingYawRad), 0.0f, std::cos(facingYawRad));

    // 長さ1どうしの内積は、2つの向きがなす角の cos になる
    // cos は角が大きいほど小さいため、内積が片側の角度の cos より小さい相手は、角度の外側にいる
    toTarget.Normalize();

    if (flatForward.Dot(toTarget) < std::cos(m_halfViewAngleRad))
    {
        m_targetVisibility = TargetVisibility::OutOfSight;
        return;
    }

    // 箱を調べるのは、距離と角度の範囲の中にいる相手だけにする。範囲の外の相手で、箱の数だけ判定しないため
    for (const BoxCollider& boxCollider : boxColliders)
    {
        // フェンスや門のように向こうが見える箱は、視線をさえぎらない
        if (!boxCollider.m_isOpaque)
        {
            continue;
        }

        if (CollisionSegmentBox(eyePosition, targetPosition, boxCollider))
        {
            m_targetVisibility = TargetVisibility::OutOfSight;
            return;
        }
    }

    m_targetVisibility = (distanceSquared <= m_nearViewDistance * m_nearViewDistance)
        ? TargetVisibility::InNearSight
        : TargetVisibility::InFarSight;
}

//----------------------------------------------------------------------------
//! 直前の UpdateTargetVisibility で判定された、見る相手のいる範囲
//----------------------------------------------------------------------------
SightSensor::TargetVisibility SightSensor::GetTargetVisibility() const
{
    return m_targetVisibility;
}

//----------------------------------------------------------------------------
//! 視界の範囲を、床に沿った扇の線で描く
//----------------------------------------------------------------------------
void SightSensor::DrawViewFan(const Vector3& viewerPosition, const Vector3& forward) const
{
    // 正面の向きを角度に直すと、扇の端と弧の点を、角度の足し算と引き算だけで求められる
    const float facingYawRad    = std::atan2(forward.x, forward.z);
    const float leftEdgeYawRad  = facingYawRad - m_halfViewAngleRad;
    const float rightEdgeYawRad = facingYawRad + m_halfViewAngleRad;
    const Vector3 center        = Vector3(viewerPosition.x, viewerPosition.y + FAN_HEIGHT_ABOVE_FLOOR, viewerPosition.z);
    const Color color           = SelectFanColor(m_targetVisibility);

    // 線の太さは、ほかの線の描画で変えられている場合があるため、描くたびに設定する
    SetLineWidth(LINE_WIDTH);

    DrawFanLine(center, CalculateArcPoint(center, leftEdgeYawRad,  m_farViewDistance), color);
    DrawFanLine(center, CalculateArcPoint(center, rightEdgeYawRad, m_farViewDistance), color);
    DrawArc(center, leftEdgeYawRad, rightEdgeYawRad, m_farViewDistance,  color);
    DrawArc(center, leftEdgeYawRad, rightEdgeYawRad, m_nearViewDistance, color);
}
