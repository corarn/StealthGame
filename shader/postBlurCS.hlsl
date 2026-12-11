//----------------------------------------------------------------------------
//! @file  postBlurCS.hlsl
//! @brief Group Shared Memory を使って、横か縦の一方向にガウスぼかしを掛けるコンピュートシェーダー
//----------------------------------------------------------------------------
// 授業の cs_gaussian_blur.fx と同じく、グループで使うピクセルを先に Group Shared Memory に読み込んでから、重みを掛けて足す
// 1つのピクセルを 13 回読む代わりに、1つのグループが 64 + 12 ピクセルを1回ずつ読むだけで済む
// 授業は 16×16 のグループで横と縦を入れ替えて使う。ここでは 1 行（か 1 列）の 64 ピクセルを1つのグループにして、端の処理を短くした

//! 1つのグループが受け持つ、1 行の中のピクセル数。PostProcess.cpp の BLUR_GROUP_SIZE と同じ値にする
static const int GROUP_SIZE = 64;

//! ぼかしの半径（ピクセル）。1/4 の大きさの画像なので、元の画面では 24 ピクセルの半径になる
static const int KERNEL_RADIUS = 6;

//! ガウス関数の重み（σ = 3 ピクセル）。合計が 1 になるように割ってある
static const float KERNEL_WEIGHTS[KERNEL_RADIUS * 2 + 1] = {
    0.018544f, 0.034167f, 0.056332f, 0.083109f, 0.109719f, 0.129618f, 0.137023f,
    0.129618f, 0.109719f, 0.083109f, 0.056332f, 0.034167f, 0.018544f,
};

//! [b0]: PostProcess.cpp の BlurConstants の値
cbuffer BlurConstants : register(b0)
{
    uint  m_isVertical;    //!< 0 のときは横、0 以外のときは縦にぼかす
    uint3 m_padding;       //!< (未使用) 16 バイトにそろえるための埋め合わせ
}

//! [t0]: ぼかす前の画像
Texture2D<float4> sourceTexture : register(t0);

//! [u0]: ぼかした画像。sourceTexture とは別の画像にする
RWTexture2D<float4> outputTexture : register(u0);

//! 受け持つ 64 ピクセルと、その左右（か上下）の 6 ピクセルずつを置く場所
groupshared float4 sharedPixels[GROUP_SIZE + KERNEL_RADIUS * 2];

[numthreads(GROUP_SIZE, 1, 1)]
void main(uint3 groupId : SV_GroupID, uint groupIndex : SV_GroupIndex)
{
    uint widthPx  = 0;
    uint heightPx = 0;
    outputTexture.GetDimensions(widthPx, heightPx);

    // along はぼかす向きの位置、across はもう一方の向きの位置（何行目か、何列目か）
    const bool isVertical = m_isVertical != 0;
    const int2 alongAxis  = isVertical ? int2(0, 1) : int2(1, 0);
    const int2 acrossAxis = isVertical ? int2(1, 0) : int2(0, 1);
    const int  lineLength = int(isVertical ? heightPx : widthPx);
    const int  lineStart  = int(groupId.x) * GROUP_SIZE;
    const int2 lineOrigin = acrossAxis * int(groupId.y);

    // 76 ピクセルを 64 スレッドで読むため、最初の 12 スレッドは 2 つ読む。画像の外は端のピクセルを使う
    for(int i = int(groupIndex); i < GROUP_SIZE + KERNEL_RADIUS * 2; i += GROUP_SIZE) {
        const int along = clamp(lineStart + i - KERNEL_RADIUS, 0, lineLength - 1);
        sharedPixels[i] = sourceTexture[lineOrigin + alongAxis * along];
    }
    GroupMemoryBarrierWithGroupSync();

    const int along = lineStart + int(groupIndex);
    if(along >= lineLength) {
        return;
    }

    float4 sum = float4(0.0f, 0.0f, 0.0f, 0.0f);
    [unroll] for(int k = 0; k <= KERNEL_RADIUS * 2; ++k) {
        sum += sharedPixels[int(groupIndex) + k] * KERNEL_WEIGHTS[k];
    }
    outputTexture[lineOrigin + alongAxis * along] = sum;
}
