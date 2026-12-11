//----------------------------------------------------------------------------
//! @file  postCompositeVS.hlsl
//! @brief 画面全体をおおう三角形1つを作る頂点シェーダー
//----------------------------------------------------------------------------
// 頂点バッファーを使わず、頂点の番号（0・1・2）だけから位置を作る
// 画面より大きな三角形1つにすると、四角形を2つの三角形で描くより、真ん中の斜めの継ぎ目が無い

//! postCompositePS.hlsl へ渡す値
struct VertexOutput {
    float4 m_position : SV_Position;    //!< クリップ空間の位置
    float2 m_uv       : TEXCOORD0;      //!< 画面の左上を (0, 0)、右下を (1, 1) とした位置
};

//  頂点の番号から、画面全体をおおう三角形の頂点を作る
//  例：番号 0 → 左上 (-1, 1)、番号 1 → 右へはみ出した (3, 1)、番号 2 → 下へはみ出した (-1, -3)
VertexOutput main(uint vertexId : SV_VertexID)
{
    const float2 corner = float2((vertexId << 1) & 2, vertexId & 2);

    VertexOutput output;
    output.m_position = float4(corner * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
    output.m_uv       = corner;
    return output;
}
