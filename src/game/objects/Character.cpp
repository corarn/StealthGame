//----------------------------------------------------------------------------
//! @file  Character.cpp
//! @brief プレイヤーと敵の共通の親 Character の実装
//----------------------------------------------------------------------------
#include "Character.h"

#include <cfloat>    // FLT_EPSILON
#include <cmath>     // std::atan2

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
Character::Character(SceneBase* owningScene)
    : GameObject(owningScene)
{
}

//----------------------------------------------------------------------------
//! 向きと目標の速さを指定した、加速と減速のある位置の移動
//----------------------------------------------------------------------------
void Character::MoveInDirection(const Vector3& direction, float targetSpeedPerSec, float accelerationPerSec2, float deltaTimeSec)
{
    // 目標の速度へ一度に変えると動き出しと止まり方が1フレームで切り替わるため、1フレームで変える量を加速度と経過時間の積までにする
    const Vector3 targetVelocityPerSec     = direction * targetSpeedPerSec;
    const Vector3 velocityDifferencePerSec = targetVelocityPerSec - m_velocityPerSec;
    const float   differenceLengthPerSec   = velocityDifferencePerSec.Length();
    const float   maxChangePerSec          = accelerationPerSec2 * deltaTimeSec;

    // 残りの差が1フレームで変える量以下のときは、目標の速度にそろえる。そろえないと、変える量が残りの差より大きいフレームで速度が目標を超え、止まるときに速度がちょうど 0 にならない
    if (differenceLengthPerSec <= maxChangePerSec)
    {
        m_velocityPerSec = targetVelocityPerSec;
    }
    else
    {
        // else では差の長さが maxChangePerSec（0 以上）より大きいため、差の長さで割っても 0 で割ることはない
        m_velocityPerSec += velocityDifferencePerSec / differenceLengthPerSec * maxChangePerSec;
    }

    // 経過時間を掛けて、フレームレートが変わっても1秒に進む距離をそろえる
    m_srt.pos += m_velocityPerSec * deltaTimeSec;
}

//----------------------------------------------------------------------------
//! 向かせたい向きへの、体の左右の角度の補間
//----------------------------------------------------------------------------
void Character::TurnToward(const Vector3& direction, float turnRatePerFrame)
{
    // 止まっているときは atan2(0, 0) の結果が 0 になり、手を離すたびに +Z を向いてしまうため、回さない
    if (direction.x * direction.x + direction.z * direction.z < FLT_EPSILON)
    {
        return;
    }

    // モデルは rot.y が 0 のとき +Z を向き、増えると上から見て右回りに回るため、向き (x, z) の角度は atan2(x, z)
    const float targetYawRad = std::atan2(direction.x, direction.z);

    // 差を -π〜π に入れ直して近いほうへ回る。入れ直さないと、170° → -170° で 340° の遠回りになる
    // 回したあとの角度も -π〜π に入れ直し、回るたびに角度が大きくなり続けないようにする
    const float yawDifferenceRad = DirectX::XMScalarModAngle(targetYawRad - m_srt.rot.y);
    m_srt.rot.y = DirectX::XMScalarModAngle(m_srt.rot.y + yawDifferenceRad * turnRatePerFrame);
}