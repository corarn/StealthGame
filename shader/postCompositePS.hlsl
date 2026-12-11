//----------------------------------------------------------------------------
//! @file  postCompositePS.hlsl
//! @brief 下書きの画面に星空・露出・ブルームを足し、トーンマップして画面の色にするピクセルシェーダー
//----------------------------------------------------------------------------
// 何も描かれなかった所（奥行きが 1.0 のまま）を夜空とみなして、星を足す
// 露出・トーンマップ・sRGB への変換は、ここで画面全体に1回だけ行う。授業の ps_tonemap.fx と同じ流れ

//============================================================================
//! @name 星空
//============================================================================
//!@{

//! 夜空を区切るます目の細かさ。カメラの縦の画角が約 60 度で、1 ますが画面の約 5 ピクセルになる値
static const float STAR_GRID_CELLS = 140.0f;

//! 1つのますに星がある割合
static const float STAR_PROBABILITY = 0.06f;

//! 星の半径（ますの1辺を 1 とした長さ）。画面で約 1 ピクセルの点になる
static const float STAR_RADIUS_CELLS = 0.2f;

//! 一番明るい星の輝度。夜空（pbrPS.hlsl の FOG_COLOR、明るさ約 0.007）の約 40 倍
static const float STAR_RADIANCE = 0.3f;

//! 地平線から星と天の川が見え始める高さ（上向きの成分）。地平線のすぐ上は、霧で見えにくいため
static const float STAR_FADE_HEIGHT = 0.15f;

//! 天の川の地図で、帯から離れた夜空の色の倍率。授業の ps_atmosphere.fx・ps_milky_way.fx の NIGHT_SKY_TINT と同じ値
//! 地図の色をこの値で割ると、帯から離れた所が 1 になり、夜空の色（pbrPS.hlsl の FOG_COLOR）を変えずに済む
static const float3 NIGHT_SKY_TINT = float3(0.90f, 1.02f, 1.23f);

//!@}
//============================================================================
//! @name 仕上げ
//============================================================================
//!@{

//! 暗い所に掛ける色。青を少し強くして、夜の影の色にする。手本（Post.hlsl の PSTonemap）と同じ値
static const float3 SHADOW_TINT = float3(0.92f, 0.98f, 1.08f);

//! 影の色を掛け終わる明るさ（トーンマップのあと）。これより明るい所は色を変えない
static const float SHADOW_TINT_END_LUMA = 0.5f;

//! 画面の端を暗くし始める距離と、一番暗くなる距離（中心からの距離に VIGNETTE_DISTANCE_SCALE を掛けた値）
//! 遊ぶ人の目を、画面の真ん中のプレイヤーに集めるため。手本と同じ値
static const float VIGNETTE_START = 0.35f;
static const float VIGNETTE_END   = 0.95f;
static const float VIGNETTE_DISTANCE_SCALE = 1.25f;

//! 画面の四すみの明るさ（中心を 1 とした割合）
static const float VIGNETTE_CORNER_BRIGHTNESS = 0.72f;

//!@}

//! [b10]: PostProcess.cpp の CompositeConstants の値。F1 の窓のつまみで変わる
cbuffer CompositeConstants : register(b10)
{
    float4 m_worldToGalacticX;          //!< [xyz]: ワールドの向きを銀河座標へ回す行列の 1 行目
    float4 m_worldToGalacticY;          //!< [xyz]: 同じ行列の 2 行目
    float4 m_worldToGalacticZ;          //!< [xyz]: 同じ行列の 3 行目
    float  m_exposureCompensationEv;    //!< 自動露出の上に掛ける明るさの補正。1.0 増えるごとに 2 倍
    float  m_bloomStrength;             //!< ブルームを足す強さ
    float  m_milkyWayStrength;          //!< 天の川の帯の濃さ。0 で帯なし、1 で授業の地図そのまま
    float  m_compositePadding;          //!< (未使用) 16 バイト境界までの埋め合わせ
}

//! [b7]: CEnvironmentCube.cpp の CBCamera の値。3D の描画で設定された値が残っているものを読む
cbuffer CameraConstants : register(b7)
{
    float4 m_cameraPosition;    //!< (未使用) CBCamera とメンバーの並びを一致させるための宣言
    float4 m_cameraRight;       //!< 右方向に tan(fovY/2) とアスペクト比を掛けたもの
    float4 m_cameraUp;          //!< 上方向に tan(fovY/2) を掛けたもの
    float4 m_cameraForward;     //!< 前方向の単位ベクトル
}

//! [t0]: 下書きの画面（リニアの輝度）
Texture2D<float4> sceneTexture : register(t0);

//! [t1]: 下書きの画面の奥行き。何も描かれなかった所は 1.0
Texture2D<float> depthTexture : register(t1);

//! [t2]: postBlurCS.hlsl でぼかした、明るい所の画像（1/4 の大きさ。露出を掛けたあとの値）
Texture2D<float4> bloomTexture : register(t2);

//! [t3]: postExposureCS.hlsl が書いた露出の状態。[x]: 今の露出（log2）
StructuredBuffer<float2> exposureState : register(t3);

//! [t4]: postMilkyWayCS.hlsl が焼き付けた天の川の全天の地図。[rgb]: 夜空の色の倍率  [a]: 塵の透過率
Texture2D<float4> milkyWayTexture : register(t4);

//! [s1]: ブルームの画像を、画面の大きさへ線形補間で広げる。s0 は 3D の描画のサンプラーが入っているため使わない
SamplerState linearClampSampler : register(s1);

//! [s2]: 天の川の地図を読む。銀河経度の 180 度と -180 度の境目がつながるように、横はくり返す
SamplerState linearWrapSampler : register(s2);

//! postCompositeVS.hlsl から受け取る値
struct VertexOutput {
    float4 m_position : SV_Position;    //!< ピクセルの中心の位置（ピクセル）
    float2 m_uv       : TEXCOORD0;      //!< 画面の左上を (0, 0)、右下を (1, 1) とした位置
};

//  3つの数から、0 以上 1 未満の決まった乱数を作る。同じますからは、いつも同じ値が出る
float HashToUnit(float3 value)
{
    value  = frac(value * 0.1031f);
    value += dot(value, value.zyx + 31.32f);
    return frac((value.x + value.y) * value.z);
}

//  夜空のある向きに見える星の輝度
//  @param  [in] direction カメラから見た向き（単位ベクトル）
//  @return 星の無い向きと、地平線より下の向きでは 0
float3 ComputeStarRadiance(float3 direction)
{
    if(direction.y <= 0.0f) {
        return float3(0.0f, 0.0f, 0.0f);
    }

    // 向きを 140 倍した点が入っている立方体のますに、星を1つ置くかどうかを、ますの位置から決める
    const float3 cell = floor(direction * STAR_GRID_CELLS);
    if(HashToUnit(cell) > STAR_PROBABILITY) {
        return float3(0.0f, 0.0f, 0.0f);
    }

    // 星の位置は、ますの真ん中付近で少しずらす。ますの端に置くと、隣のますとの境目で星が欠けるため
    const float3 starOffset    = float3(HashToUnit(cell + 11.0f), HashToUnit(cell + 23.0f), HashToUnit(cell + 37.0f));
    const float3 starDirection = normalize(cell + 0.3f + 0.4f * starOffset);

    // 2つの向きの間の角度を、ますの数で表した距離
    const float distanceCells = length(cross(direction, starDirection)) * STAR_GRID_CELLS;
    const float shape         = saturate(1.0f - distanceCells / STAR_RADIUS_CELLS);

    // 星ごとに明るさと色を少し変える。白から青白い星と、黄色い星を混ぜる
    const float  brightness = lerp(0.15f, 1.0f, HashToUnit(cell + 51.0f));
    const float3 tint       = lerp(float3(0.75f, 0.85f, 1.0f), float3(1.0f, 0.9f, 0.7f), HashToUnit(cell + 67.0f));
    const float  fade       = smoothstep(0.0f, STAR_FADE_HEIGHT, direction.y);

    return tint * (STAR_RADIANCE * brightness * shape * shape * fade);
}

//  夜空のある向きの、天の川の地図の値
//  向きから銀河経度・銀河緯度を作る式は、授業の ps_atmosphere.fx の ToGalactic・SampleMilkyWay と同じ
//  @return [rgb]: 夜空の色の倍率（帯から離れた所で約 NIGHT_SKY_TINT）  [a]: 塵の透過率（塵の無い所で 1）
float4 SampleMilkyWay(float3 direction)
{
    const float3 galactic = float3(dot(m_worldToGalacticX.xyz, direction), dot(m_worldToGalacticY.xyz, direction), dot(m_worldToGalacticZ.xyz, direction));
    const float  pi       = 3.14159265f;
    const float2 uv       = float2(atan2(galactic.y, galactic.x) * (1.0f / (2.0f * pi)) + 0.5f, asin(clamp(galactic.z, -1.0f, 1.0f)) * (1.0f / pi) + 0.5f);
    return milkyWayTexture.SampleLevel(linearWrapSampler, uv, 0.0f);
}

//  ACES のトーンマップの近似（Narkowicz）。明るさの範囲の広い値を 0〜1 に収める
//  授業の第4回の配布物と、手本の Post.hlsl の TonemapACES と同じ係数
float3 ApplyAcesTonemap(float3 linearColor)
{
    const float a = 2.51f;
    const float b = 0.03f;
    const float c = 2.43f;
    const float d = 0.59f;
    const float e = 0.14f;
    return saturate((linearColor * (a * linearColor + b)) / (linearColor * (c * linearColor + d) + e));
}

//  リニアの値を、モニターに送る sRGB の値に直す
float3 ConvertLinearToSrgb(float3 linearColor)
{
    linearColor       = max(linearColor, 0.0f.xxx);
    const float3 low  = linearColor * 12.92f;
    const float3 high = 1.055f * pow(linearColor, 1.0f / 2.4f) - 0.055f;
    return lerp(low, high, step(0.0031308f.xxx, linearColor));
}

//  画面の位置から、-1〜1 のディザの値を作る。暗い夜空のなめらかな色の変化に、しま模様が出ないようにする
//  授業の ps_tonemap.fx の TriangularDither と同じ考え方
float ComputeTriangularDither(float2 pixel)
{
    return HashToUnit(float3(pixel, 0.0f)) + HashToUnit(float3(pixel, 19.19f)) - 1.0f;
}

float4 main(VertexOutput input) : SV_Target0
{
    const int3 pixel    = int3(int2(input.m_position.xy), 0);
    float3     radiance = sceneTexture.Load(pixel).rgb;

    if(depthTexture.Load(pixel) >= 1.0f) {
        const float2 ndc       = float2(input.m_uv.x * 2.0f - 1.0f, 1.0f - input.m_uv.y * 2.0f);
        const float3 direction = normalize(m_cameraForward.xyz + ndc.x * m_cameraRight.xyz + ndc.y * m_cameraUp.xyz);
        // 天の川の帯の所だけ夜空を明るくし、暗い塵の筋の所は暗くする。地平線の近くは星と同じく消す
        const float4 milkyWay = SampleMilkyWay(direction);
        const float  strength = m_milkyWayStrength * smoothstep(0.0f, STAR_FADE_HEIGHT, direction.y);
        radiance *= max(1.0f.xxx + (milkyWay.rgb / NIGHT_SKY_TINT - 1.0f.xxx) * strength, 0.0f.xxx);

        // 塵の向こうの星は、塵で隠れて暗くなる
        radiance += ComputeStarRadiance(direction) * lerp(1.0f, milkyWay.a, saturate(strength));
    }

    // ブルームは露出を掛けたあとの値のため、明るさの補正だけを掛ける
    const float compensation = exp2(m_exposureCompensationEv);
    const float exposure     = exp2(exposureState[0].x) * compensation;
    float3 color = radiance * exposure + bloomTexture.SampleLevel(linearClampSampler, input.m_uv, 0.0f).rgb * (m_bloomStrength * compensation);
    color        = ApplyAcesTonemap(color);

    // 暗い所だけを少し青くして、明るい所の色は変えない
    const float luma = dot(color, float3(0.2126f, 0.7152f, 0.0722f));
    color            = lerp(color * SHADOW_TINT, color, smoothstep(0.0f, SHADOW_TINT_END_LUMA, luma));

    // 画面の端を暗くする
    const float vignette = 1.0f - smoothstep(VIGNETTE_START, VIGNETTE_END, length(input.m_uv - 0.5f) * VIGNETTE_DISTANCE_SCALE);
    color               *= lerp(VIGNETTE_CORNER_BRIGHTNESS, 1.0f, vignette);

    color        = ConvertLinearToSrgb(color);
    color        = saturate(color + ComputeTriangularDither(input.m_position.xy).xxx * (1.0f / 255.0f));

    return float4(color, 1.0f);
}
