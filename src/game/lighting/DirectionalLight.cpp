//----------------------------------------------------------------------------
//! @file  DirectionalLight.cpp
//! @brief ステージ全体を同じ向きから照らす光 DirectionalLight の実装
//----------------------------------------------------------------------------
#include "DirectionalLight.h"

namespace
{
    //============================================================================
    //! @name 月の光
    //============================================================================
    //!@{

    //! 光が進む向き。stage.json の moon.dir の値で、長さは 1。y が負なので上から下へ進む
    constexpr Vector3 LIGHT_DIRECTION = Vector3(0.4192f, -0.7585f, -0.499f);

    //! 光の色。stage.json の moon.color の値で、青みのある夜の月の色
    constexpr Color LIGHT_COLOR = Color(0.55f, 0.65f, 0.9f, 1.0f);

    //! LIGHT_COLOR に掛ける強さ。stage.json の moon.intensity の値
    constexpr float INTENSITY = 0.35f;

    //! 全方向から一様に当たる光の強さ。月の光だけでは、影の側が真っ黒で形が見えない
    //! 0.3 は、画面を見て決めた仮の値
    constexpr float AMBIENT = 0.3f;

    //!@}

}    // namespace

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
DirectionalLight::DirectionalLight(SceneBase* owningScene)
    : GameObject(owningScene)
{
}

//----------------------------------------------------------------------------
//! シーンに入ったときの準備
//----------------------------------------------------------------------------
void DirectionalLight::Init()
{
    m_light = LIGHT
    {
        .Enable    = TRUE,              // FALSE の場合、シェーダー側で光の計算が行われない
        .Direction = Vector4(           // 位置ではなく向きなので w は 0
            LIGHT_DIRECTION.x,
            LIGHT_DIRECTION.y,
            LIGHT_DIRECTION.z,
            0.0f),
        .Diffuse   = Color(             // 色と強さを掛けた値をシェーダーへ渡す取り決め
            LIGHT_COLOR.x * INTENSITY,
            LIGHT_COLOR.y * INTENSITY,
            LIGHT_COLOR.z * INTENSITY,
            1.0f),
        .Ambient   = Color(             // 色の偏りを付けない灰色
            AMBIENT,
            AMBIENT,
            AMBIENT,
            1.0f),
    };
}

//----------------------------------------------------------------------------
//! 1フレームぶんの状態の更新
//----------------------------------------------------------------------------
void DirectionalLight::Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    // 光は時間で変わらないため、更新するものはない
}

//----------------------------------------------------------------------------
//! GPU への光の転送
//----------------------------------------------------------------------------
void DirectionalLight::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    Renderer::SetLight(m_light);
}

//----------------------------------------------------------------------------
//! シーンから消えるときの後片付け
//----------------------------------------------------------------------------
void DirectionalLight::Dispose()
{
    // m_light は DirectionalLight と一緒に破棄されるため、ここで解放するものはない
}
