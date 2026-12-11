//----------------------------------------------------------------------------
//! @file  postBrightCS.hlsl
//! @brief ブルームのもとになる、明るい所だけを 1/4 の大きさで取り出すコンピュートシェーダー
//----------------------------------------------------------------------------
// 露出を掛けたあとの明るさで決めるため、暗い所に目が慣れたときは、弱い灯りもにじむ

//! 1つのグループの縦と横のスレッド数。PostProcess.cpp の BLOOM_GROUP_SIZE と同じ値にする
static const uint GROUP_SIZE = 16;

//! にじみ始める明るさ（露出を掛けたあと）。1.0 は、トーンマップのあとでほぼ白に近い明るさ
//! 手本（Post.hlsl の PSBloomDown）と同じ 1.1 にした
static const float BLOOM_THRESHOLD = 1.1f;

//! しきい値の前後で、にじみを 0 から少しずつ増やす幅。急に光り始めて、縁がちらつくのを防ぐ
static const float BLOOM_KNEE = 0.5f;

//! 1つのピクセルが持てる明るさの上限。画面の一点だけが極端に明るいと、大きな光の玉になるのを防ぐ
//! 手本と同じ 9.0。手本では 24 で灯りのまわりに大きな白い玉が出たため、9.0 に下げている
static const float MAX_BRIGHTNESS = 9.0f;

//! [t0]: 下書きの画面（リニアの輝度）
Texture2D<float4> sceneTexture : register(t0);

//! [t1]: postExposureCS.hlsl が書いた露出の状態。[x]: 今の露出（log2）
StructuredBuffer<float2> exposureState : register(t1);

//! [s0]: 4 ピクセル分を1回で平均するための線形補間
SamplerState linearClampSampler : register(s0);

//! [u0]: 明るい所だけを取り出した、1/4 の大きさの画像
RWTexture2D<float4> brightTexture : register(u0);

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void main(uint3 dispatchThreadId : SV_DispatchThreadID)
{
    uint brightWidthPx  = 0;
    uint brightHeightPx = 0;
    brightTexture.GetDimensions(brightWidthPx, brightHeightPx);
    if(any(dispatchThreadId.xy >= uint2(brightWidthPx, brightHeightPx))) {
        return;
    }

    // 1つのピクセルが下書きの 4×4 ピクセルに当たる。真ん中から 1 ピクセルずつずらした 4 か所を線形補間で読むと、16 ピクセルの平均になる
    const float2 texelSize = 1.0f / float2(brightWidthPx, brightHeightPx);
    const float2 center    = (float2(dispatchThreadId.xy) + 0.5f) * texelSize;
    const float2 quarter   = texelSize * 0.25f;
    float3 radiance = sceneTexture.SampleLevel(linearClampSampler, center + float2(-quarter.x, -quarter.y), 0.0f).rgb;
    radiance       += sceneTexture.SampleLevel(linearClampSampler, center + float2( quarter.x, -quarter.y), 0.0f).rgb;
    radiance       += sceneTexture.SampleLevel(linearClampSampler, center + float2(-quarter.x,  quarter.y), 0.0f).rgb;
    radiance       += sceneTexture.SampleLevel(linearClampSampler, center + float2( quarter.x,  quarter.y), 0.0f).rgb;

    const float3 exposed    = min(radiance * 0.25f * exp2(exposureState[0].x), MAX_BRIGHTNESS.xxx);
    const float  brightness = max(exposed.r, max(exposed.g, exposed.b));

    // しきい値の前後 BLOOM_KNEE の幅は 2 次式でなめらかにつなぎ、その先はしきい値を超えた分だけを残す
    float softPart = clamp(brightness - BLOOM_THRESHOLD + BLOOM_KNEE, 0.0f, 2.0f * BLOOM_KNEE);
    softPart       = softPart * softPart / (4.0f * BLOOM_KNEE + 1.0e-5f);
    const float contribution = max(softPart, brightness - BLOOM_THRESHOLD) / max(brightness, 1.0e-5f);

    brightTexture[dispatchThreadId.xy] = float4(exposed * contribution, 1.0f);
}
