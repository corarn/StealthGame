//----------------------------------------------------------------------------
//! @file  Collision.cpp
//! @brief ゲームの物どうしの当たり判定の関数の実装
//----------------------------------------------------------------------------
#include "Collision.h"

#include <array>      // std::array
#include <cmath>      // std::sin・std::cos・std::abs・std::fmin・std::fmax
#include <cstddef>    // std::size_t

#include "../objects/BoxCollider.h"    // 引数 boxCollider のメンバーを読むため

namespace
{
    //============================================================================
    //! @name 線分と箱の判定
    //============================================================================
    //!@{

    //! 線分の向きの、箱の1つの軸の成分がこれより小さい場合は、線分がその軸の面と平行な扱いにする。0 で割ると割合が計算できず、0 に近い値で割ると割合がとても大きな値になるため
    //! 0.000001m（1 マイクロメートル）は、ステージの大きさ（約 90m）に対して判定の結果が変わらない小ささの値
    constexpr float PARALLEL_THRESHOLD = 1.0e-6f;

    //!@}

}    // namespace

//----------------------------------------------------------------------------
//! 線分が、Y 軸のまわりに回った箱の中を通るかの判定
//----------------------------------------------------------------------------
bool CollisionSegmentBox(const Vector3& start, const Vector3& end, const BoxCollider& boxCollider)
{
    // BoxCollider の回転の決まり（0 で回っていない、増えると上から見て右回り）で回した、箱の X 軸と Z 軸の向き。Y 軸は回らないため (0, 1, 0) のまま
    const float sinYaw = std::sin(boxCollider.m_yawRad);
    const float cosYaw = std::cos(boxCollider.m_yawRad);
    const Vector3 boxAxisX = Vector3(cosYaw, 0.0f, -sinYaw);
    const Vector3 boxAxisZ = Vector3(sinYaw, 0.0f, cosYaw);

    // 箱の中心から見た始点と、線分の向きを、箱の軸との内積で箱の向きの座標に直す。直したあとは、回っていない箱として軸ごとに調べられる
    const Vector3 toStart = start - boxCollider.m_center;
    const Vector3 segment = end - start;
    const std::array<float, 3> localStart = { toStart.Dot(boxAxisX), toStart.y, toStart.Dot(boxAxisZ) };
    const std::array<float, 3> localSegment = { segment.Dot(boxAxisX), segment.y, segment.Dot(boxAxisZ) };
    const std::array<float, 3> halfSize = { boxCollider.m_halfSize.x, boxCollider.m_halfSize.y, boxCollider.m_halfSize.z };

    // 線分の上の点は「始点 ＋ 割合 × 線分の向き」で、割合 0 が始点、1 が終点。3つの軸の全部で箱の幅の中にいる割合の区間を、軸ごとに狭める
    float enterRatio = 0.0f;
    float exitRatio = 1.0f;

    for (std::size_t axis = 0; axis < localStart.size(); ++axis)
    {
        // 面と平行な線分は、この軸の位置が変わらない。始点が箱の幅の外なら、線分のどこも箱の中に入らない
        if (std::abs(localSegment[axis]) < PARALLEL_THRESHOLD)
        {
            if (localStart[axis] < -halfSize[axis] || localStart[axis] > halfSize[axis])
            {
                return false;
            }

            continue;
        }

        // 箱の - 側の面と + 側の面を通る割合。直線と平面の交点と同じく、面までの距離を、割合 1 あたりに進む距離で割る
        const float minusFaceRatio = (-halfSize[axis] - localStart[axis]) / localSegment[axis];
        const float plusFaceRatio = (halfSize[axis] - localStart[axis]) / localSegment[axis];

        // 線分が - の向きに進む場合は + 側の面を先に通るため、小さいほうの割合で箱に入り、大きいほうの割合で箱から出る
        // std::min・std::max は、windows.h の min・max マクロと同じ名前のためマクロに置き換えられ、ビルドエラーになる。同じ結果になる std::fmin・std::fmax を使う
        enterRatio = std::fmax(enterRatio, std::fmin(minusFaceRatio, plusFaceRatio));
        exitRatio = std::fmin(exitRatio, std::fmax(minusFaceRatio, plusFaceRatio));

        // ある軸で箱に入る前に、別の軸で箱から出ている場合は、3つの軸で同時に箱の中にいる割合が無い
        if (enterRatio > exitRatio)
        {
            return false;
        }
    }

    return true;
}
