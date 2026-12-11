//----------------------------------------------------------------------------
//! @file  postLuminanceCS.hlsl
//! @brief 下書きの画面の明るさを、スレッドグループごとに合計するコンピュートシェーダー
//----------------------------------------------------------------------------
// 画面を 4×4 ピクセルのます目に分け、1つのますを1つのスレッドが測る
// グループ（16×16 スレッド）の中の合計は、Group Shared Memory で半分ずつ足して求める
// グループごとの合計を1つにまとめて露出を決めるのは postExposureCS.hlsl

//! 1つのグループの縦と横のスレッド数。PostProcess.cpp の LUMINANCE_GROUP_SIZE と同じ値にする
static const uint GROUP_SIZE = 16;

//! 1つのグループのスレッド数。半分ずつ足すため、2 の累乗にする
static const uint THREAD_COUNT = GROUP_SIZE * GROUP_SIZE;

//! 1つのスレッドが測る、ます目の1辺のピクセル数。PostProcess.cpp の LUMINANCE_CELL_SIZE_PX と同じ値にする
static const uint CELL_SIZE_PX = 4;

//! リニアの RGB から明るさを求める係数。sRGB（Rec.709）の原色の値
static const float3 LUMA_COEFFICIENTS = float3(0.2126f, 0.7152f, 0.0722f);

//! 真っ黒な夜空のピクセルで log2 が -無限大にならないための下限
//! 夜空が多い画面で平均が下がりすぎて、露出が上がりすぎないように、1e-4 と大きめにした
static const float LUMA_FLOOR = 1.0e-4f;

//! 画面の真ん中ほど重く測るときの広がり（画面の高さを 1 とした長さ）
//! 授業の ps_luminance.fx は 0.12（スポット測光）。ステルスでは画面の端の暗がりも見たいため、広めの 0.35 にした
static const float CENTER_WEIGHT_SIGMA = 0.35f;

//! [t0]: 下書きの画面（リニアの輝度）
Texture2D<float4> sceneTexture : register(t0);

//! [s0]: ます目の真ん中を、まわりの4ピクセルの平均で読むための線形補間
SamplerState linearClampSampler : register(s0);

//! [u0]: グループごとの合計。[x]: 重み×log2(明るさ) の合計  [y]: 重みの合計
RWStructuredBuffer<float2> groupSums : register(u0);

//! グループの中の合計を求める作業場所
groupshared float2 sharedSums[THREAD_COUNT];

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void main(uint3 groupId : SV_GroupID, uint3 dispatchThreadId : SV_DispatchThreadID, uint groupIndex : SV_GroupIndex)
{
    uint sceneWidthPx  = 0;
    uint sceneHeightPx = 0;
    sceneTexture.GetDimensions(sceneWidthPx, sceneHeightPx);
    const uint2 cellCount = uint2(sceneWidthPx, sceneHeightPx) / CELL_SIZE_PX;

    // 画面の外にはみ出したスレッドは、重み 0 として合計に入れる
    float2 weightedSum = float2(0.0f, 0.0f);
    if(all(dispatchThreadId.xy < cellCount)) {
        const float2 uv        = (float2(dispatchThreadId.xy) + 0.5f) / float2(cellCount);
        const float3 radiance  = sceneTexture.SampleLevel(linearClampSampler, uv, 0.0f).rgb;
        const float  log2Luma  = log2(max(dot(radiance, LUMA_COEFFICIENTS), LUMA_FLOOR));
        const float  aspect    = float(sceneWidthPx) / float(sceneHeightPx);
        const float2 offset    = float2((uv.x - 0.5f) * aspect, uv.y - 0.5f);
        const float  weight    = exp(-dot(offset, offset) / (2.0f * CENTER_WEIGHT_SIGMA * CENTER_WEIGHT_SIGMA));
        weightedSum            = float2(weight * log2Luma, weight);
    }
    sharedSums[groupIndex] = weightedSum;
    GroupMemoryBarrierWithGroupSync();

    // 前半のスレッドが後半の値を足す。これを 256 → 128 → … → 1 と繰り返すと、0 番に全員の合計が残る
    [unroll] for(uint stride = THREAD_COUNT / 2; stride > 0; stride >>= 1) {
        if(groupIndex < stride) {
            sharedSums[groupIndex] += sharedSums[groupIndex + stride];
        }
        GroupMemoryBarrierWithGroupSync();
    }

    if(groupIndex == 0) {
        const uint groupCountX = (cellCount.x + GROUP_SIZE - 1) / GROUP_SIZE;
        groupSums[groupId.y * groupCountX + groupId.x] = sharedSums[0];
    }
}
