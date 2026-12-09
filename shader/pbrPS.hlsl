//----------------------------------------------------------------------------
//! @file   frost_full_pbrPS.hlsl
//! @brief  雪の夜のステージ全体を描くパスのピクセルステージで、月・夜空の環境光・ステージの灯り・霧を合わせた表示色を作る
//! @detail 直接光は Cook-Torrance（GGX・Smith・Schlick）で計算します。
//!         環境光は半球ライティング、ステージの灯りは傘つきの点光源（STAGE_LIGHTS の表）、霧は距離に比例する線形フォグです。
//!         IBL と法線マップは使いません。エンジンに影を描く仕組みがないため、影は灯りの光を壁やコンテナがさえぎる分だけを、軸に平行な箱（OCCLUDER_BOXES の表）で調べて計算します。
//----------------------------------------------------------------------------

//--------------------------------------------------------------
//! 頂点ステージからピクセルステージへ渡す頂点データの構造体
//! @detail pbrVS.hlsl の頂点ステージで生成された頂点データが、ラスタライザで補間されて frost_full_pbrPS.hlsl で読み出されます。
//!         宣言の本体は pbr_io.hlsl の PBR_PS_IN と完全に一致させてください。
//--------------------------------------------------------------
struct VertexOutput {
    //! ラスタライズ後のピクセル座標。このピクセルステージでは読み出さない
    float4 m_position : SV_POSITION;

    //! ワールド空間の位置（メートル）。ラスタライザで補間された値
    float3 m_worldPosition : TEXCOORD1;

    //! ワールド空間の法線。ラスタライザで補間された値で、長さが 1 からずれるため正規化してから使う
    float3 m_worldNormal : TEXCOORD2;

    //! テクスチャ座標。ラスタライザで補間された値。[s0] がラップのため、0〜1 の外の値でも読み出せる
    float2 m_texcoord : TEXCOORD0;

    //! [xyz_]: 環境光の遮蔽（0.0〜1.0、1.0 は遮蔽なし）   [___w]: 不透明度
    //! 4 成分とも、ラスタライザで補間された値
    float4 m_diffuse : COLOR0;
};

//--------------------------------------------------------------
//! サブセットごとの材質の構造体
//! @detail common.hlsl の MATERIAL を frost_full_pbrPS.hlsl へ複製したものです。
//!         メンバーの型と並び順は common.hlsl の MATERIAL、renderer.h の MATERIAL と完全に一致させてください。
//--------------------------------------------------------------
struct Material {
    //! (未使用) renderer.h の MATERIAL とメンバーの並びを一致させるための宣言。値は環境光の反射色
    float4 m_ambient;

    //! 拡散反射色（リニア）。m_isMaterialColorUsed が 0 以外の場合に基本色へ掛ける
    float4 m_diffuse;

    //! (未使用) renderer.h の MATERIAL とメンバーの並びを一致させるための宣言。値は鏡面反射色
    float4 m_specular;

    float4 m_emission;    //!< 自己発光色（リニア）。光が当たらない面でも、この輝度を足す

    //! (未使用) renderer.h の MATERIAL とメンバーの並びを一致させるための宣言。値は光沢度
    float m_shininess;

    //! テクスチャが [t0] に設定されている場合は true
    bool m_isTextureEnabled;

    //! (未使用) 16 バイト境界までの埋め合わせ。renderer.h の MATERIAL の Dummy に対応
    float2 m_padding;
};

//--------------------------------------------------------------
//! 平行光源と環境光の構造体
//! @detail common.hlsl の LIGHT を frost_full_pbrPS.hlsl へ複製したものです。
//!         メンバーの型と並び順は common.hlsl の LIGHT、renderer.h の LIGHT と完全に一致させてください。
//--------------------------------------------------------------
struct Light {
    bool m_isEnabled;    //!< 平行光源で照らす場合は true

    //! (未使用) 16 バイト境界までの埋め合わせ。renderer.h の LIGHT の Dummy に対応
    bool3 m_padding;

    //! [xyz_]: 光が進む向き（ワールド空間）   [___w]: 未使用
    float4 m_direction;

    //! [xyz_]: 平行光源の色と強さ（リニア）   [___w]: 未使用
    float4 m_diffuse;

    //! [xyz_]: 環境光の色と強さ（リニア）   [___w]: 未使用
    float4 m_ambient;
};

//--------------------------------------------------------------
//! ステージに置いた灯り 1 つの構造体
//! @detail 値は定数バッファーではなく、このファイルの STAGE_LIGHTS の表に置きます。
//!         エンジンには stage.json を読み込む仕組みがないため、灯りの値をシェーダーの定数にしています。
//--------------------------------------------------------------
struct StageLight {
    float3 m_position;    //!< 灯りの位置（ワールド空間、メートル）

    //! 光が届く距離（メートル）。この距離で光の強さがちょうど 0.0 になるため、この距離より遠い面では灯りの計算を飛ばす
    float m_radius;

    //! 灯りの色に強さを掛けた値（リニア）。灯りから 1m 離れた面に届く光は、この値の約半分の強さになる
    float3 m_color;

    //! 傘の内側の角度のコサイン。光の軸からこの角度までは全部の強さで照らす。全方向を照らす灯りは -1.0
    float m_coneInnerCos;

    //! 光の軸の向き（ワールド空間、正規化済み）。灯りから、照らす先へ向かう
    float3 m_direction;

    //! 傘の外側の角度のコサイン。光の軸からこの角度より外側は照らさない。全方向を照らす灯りは -2.0
    float m_coneOuterCos;

    //! OCCLUDER_BOXES の中で、この灯りの光をさえぎる箱が始まる番号
    int m_occluderBoxStart;

    //! この灯りの光をさえぎる箱の数（0〜MAX_OCCLUDER_BOXES_PER_LIGHT）。0 の場合は、どの箱にもさえぎられない
    int m_occluderBoxCount;
};

//--------------------------------------------------------------
//! 灯りの光をさえぎる、軸に平行な箱の構造体
//--------------------------------------------------------------
struct OccluderBox {
    float3 m_min;    //!< x・y・z が最小の角（ワールド空間、メートル）
    float3 m_max;    //!< x・y・z が最大の角（ワールド空間、メートル）
};

//============================================================================
//! @name 定数バッファー
//============================================================================
//!@{

//! [b3]: renderer.h の MATERIAL の値が書き込まれる定数バッファー
cbuffer MaterialConstants : register(b3)
{
    Material m_material;    //!< 描画中のサブセットの材質
}

//! [b4]: renderer.h の LIGHT の値が書き込まれる定数バッファー
cbuffer LightConstants : register(b4)
{
    Light m_light;    //!< 月の光（平行光源）と環境光
}

//! [b7]: CEnvironmentCube.cpp の CBCamera の値が書き込まれる定数バッファー
cbuffer CameraConstants : register(b7)
{
    //! [xyz_]: ワールド空間のカメラ位置（メートル）   [___w]: 未使用
    float4 m_cameraPosition;

    //! (未使用) CBCamera とメンバーの並びを一致させるための宣言。値は右方向に tan(fovY/2) とアスペクト比を掛けたもの
    float4 m_cameraRight;

    //! (未使用) CBCamera とメンバーの並びを一致させるための宣言。値は上方向に tan(fovY/2) を掛けたもの
    float4 m_cameraUp;

    //! (未使用) CBCamera とメンバーの並びを一致させるための宣言。値は前方向の単位ベクトル
    float4 m_cameraForward;
}

//! [b8]: CPbrMaterial.cpp の CBPbrMaterial の値が書き込まれる定数バッファー
cbuffer PbrMaterialConstants : register(b8)
{
    //! 基本色（リニア）。次の m_pbrMetallic と同じ float4 レジスタの xyz に置かれる
    float3 m_pbrAlbedo;

    //! 金属度。0.0 は誘電体、1.0 は金属。範囲外の値は 0.0〜1.0 に収めて使う
    float m_pbrMetallic;

    //! 粗さ。0.0 は鏡、1.0 は完全に粗い面。MIN_ROUGHNESS〜1.0 に収めて使う
    float m_pbrRoughness;

    //! 環境光の遮蔽（0.0〜1.0）。1.0 は遮蔽なしで、環境光をそのまま足す
    float m_pbrAmbientOcclusion;

    //! 0 以外の場合は基本色に [t0] のテクスチャを掛ける
    int m_isAlbedoTextureUsed;

    //! 0 以外の場合は基本色に拡散反射色を掛け、頂点カラーを環境光の遮蔽と不透明度として使う
    int m_isMaterialColorUsed;

    //! 手入力のフレネル値。次の m_pbrF0Mode と同じ float4 レジスタの xyz に置かれる
    float3 m_pbrF0;

    //! 0 の場合は F0 を金属度から計算し、0 以外の場合は m_pbrF0 を F0 として使う
    int m_pbrF0Mode;
}

//! [b9]: CEnvironmentCube.cpp の CBEnv の値が書き込まれる定数バッファー
cbuffer EnvironmentConstants : register(b9)
{
    float m_exposureEv;    //!< 露出（EV）。1.0 増えるごとに明るさが 2 倍になる

    //! (未使用) 16 バイト境界までの埋め合わせ。CEnvironmentCube.cpp の CBEnv の Padding に対応
    float3 m_environmentPadding;
}

//!@}
//============================================================================
//! @name テクスチャリソース
//============================================================================
//!@{

//! [t0]: 基本色のテクスチャ。UNORM 形式で作られるため、Sample で読み出した値は sRGB の値のまま
//!       anisotropicWrapSampler の異方性フィルタで補間し、ミップレベルはテクスチャ座標の画面上の変化量から選ばれる
Texture2D<float4> albedoTexture : register(t0);

//!@}
//============================================================================
//! @name サンプラー
//============================================================================
//!@{

//! [s0]: 異方性フィルタ（最大異方性 4）、ラップ。[t0] を Sample で読み出すときに使う
SamplerState anisotropicWrapSampler : register(s0);

//!@}
//============================================================================
//! @name 定数
//============================================================================
//!@{

//! 円周率。Lambert の拡散反射と GGX の法線分布関数の正規化に使う
static const float PI = 3.14159265f;

//! 誘電体の垂直入射での反射率。屈折率 1.5 の物質の値 ((1.5 - 1) / (1.5 + 1))^2 で、多くの誘電体の近似として使う
static const float DIELECTRIC_F0 = 0.04f;

//! 粗さの下限。0.0 に近いと鏡面反射が 1 画素に集まり、カメラを動かしたときにちらつく
static const float MIN_ROUGHNESS = 0.04f;

//! 上を向いた面に掛ける環境光の色。夜空の青。m_light.m_ambient に掛けるため、明るさは C++ 側の環境光の強さで調整できる
static const float3 SKY_AMBIENT_TINT = float3(0.24f, 0.37f, 0.75f);

//! 下を向いた面に掛ける環境光の色。雪面からの照り返しで、空より暗い
static const float3 GROUND_AMBIENT_TINT = float3(0.17f, 0.21f, 0.32f);

//! 月の光の強さに掛ける倍率。環境光を暗くした分、面の向きによる明るさの差を月の光で作る
static const float MOON_INTENSITY_SCALE = 2.0f;

//! 灯りの光がさえぎられるかを調べる線分の始点を、面から法線の向きへ離す距離（メートル）
//! 箱の面の上にある表面（壁、コンテナの側面）を、箱の外から調べるための値
static const float LIGHT_SHADOW_NORMAL_OFFSET = 0.05f;

//! 霧の色（表示値）。renderer.cpp の Renderer::Begin で画面を塗りつぶす色と同じ値にする
static const float3 FOG_COLOR = float3(0.10f, 0.18f, 0.55f);

//! 霧が掛かり始める、カメラからの距離（メートル）。広場の向かいの建物（約 30m 先）までは、灯りの色を霧で薄めない
static const float FOG_START_DISTANCE = 30.0f;

//! 霧が最も濃くなる、カメラからの距離（メートル）。敷地の対角線（約 114m）より長くして、敷地の中の物を霧で消さない
static const float FOG_END_DISTANCE = 120.0f;

//! 最も濃い霧で、霧の色を混ぜる割合。1.0 にすると遠くの形が背景に溶けて消えるため、敷地の外の丘と木（100m より先）の形が残る値にする
static const float FOG_MAX_AMOUNT = 0.75f;

//!@}
//============================================================================
//! @name ステージの灯りの表
//============================================================================
//!@{

// <generated-stage-lights>
// Scripts/make_full_shader.py で LevelData/full/stage.json から書き出された表。手で書き換えない
// 表の 1 行に灯りか箱を 1 つずつ書いた並びを保つため、clang-format で整形しない
// clang-format off

//! ステージの灯りの数。LevelData/full/stage.json の lights の要素数と同じ
static const int STAGE_LIGHT_COUNT = 34;

//! 灯りの光をさえぎる箱の数。2 つの灯りについて同じ箱を調べる場合は、表に 2 回入っている。箱が 1 つもない場合は 1
static const int OCCLUDER_BOX_COUNT = 83;

//! 灯り 1 つについて調べる箱の数の上限。箱を調べるループの回数は、どの灯りでもこの値になる
static const int MAX_OCCLUDER_BOXES_PER_LIGHT = 6;

//! ステージの灯りの表。並びは StageLight のメンバーの順
static const StageLight STAGE_LIGHTS[STAGE_LIGHT_COUNT] = {
    // WorkLamp_01
    { float3(-39.05f, 2.72f, -25.62f), 9.0f, float3(20.0f, 10.0f, 3.2f), 0.7071f, float3(0.0f, -1.0f, 0.0f), 0.1736f, 0, 4 },
    // Hangar_DoorS
    { float3(2.0f, 5.98f, -8.02f), 14.0f, float3(90.0f, 55.8f, 27.0f), 0.766f, float3(0.0f, -0.9438f, -0.3304f), 0.342f, 4, 6 },
    // Hangar_Inside
    { float3(2.0f, 6.2f, 2.0f), 18.0f, float3(110.0f, 68.2f, 33.0f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 10, 6 },
    // Hangar_SideDoorE
    { float3(16.25f, 2.57f, 8.0f), 7.0f, float3(12.0f, 7.44f, 3.6f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 16, 4 },
    // Control_Door
    { float3(6.0f, 3.61f, 17.98f), 8.0f, float3(22.0f, 13.64f, 6.6f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 20, 6 },
    // Control_Inside
    { float3(6.0f, 3.6f, 26.0f), 10.0f, float3(27.0f, 30.6f, 36.0f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 26, 6 },
    // Maint_Door
    { float3(-25.35f, 2.35f, 18.98f), 7.0f, float3(10.0f, 6.2f, 3.0f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 32, 2 },
    // Maint_Office
    { float3(-23.6f, 2.54f, 21.4f), 4.5f, float3(8.0f, 6.4f, 4.4f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 34, 0 },
    // Power_Door
    { float3(27.55f, 3.03f, -14.0f), 9.0f, float3(20.0f, 12.4f, 6.0f), 0.766f, float3(-0.2873f, -0.9578f, 0.0f), 0.2588f, 34, 4 },
    // Walkway_Lamp
    { float3(34.575f, 5.58f, 0.0f), 8.0f, float3(6.0f, 3.72f, 1.8f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 38, 1 },
    // TowerW_Flood
    { float3(-41.9144f, 7.9959f, 30.4645f), 28.0f, float3(231.4f, 244.4f, 260.0f), 0.9659f, float3(0.4504f, -0.6006f, -0.6606f), 0.866f, 39, 6 },
    // TowerW_Cabin
    { float3(-42.0f, 8.22f, 31.9f), 5.0f, float3(6.0f, 4.8f, 3.3f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 45, 0 },
    // TowerE_Flood
    { float3(41.9144f, 7.9959f, 30.4645f), 28.0f, float3(231.4f, 244.4f, 260.0f), 0.9659f, float3(-0.4504f, -0.6006f, -0.6606f), 0.866f, 45, 0 },
    // TowerE_Cabin
    { float3(42.0f, 8.22f, 31.9f), 5.0f, float3(6.0f, 4.8f, 3.3f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 45, 0 },
    // FenceLamp_01
    { float3(-26.7f, 3.094f, 33.35f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 45, 1 },
    // FenceLamp_02
    { float3(-8.9f, 3.094f, 33.35f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 46, 2 },
    // FenceLamp_03
    { float3(8.9f, 3.094f, 33.35f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 48, 4 },
    // FenceLamp_04
    { float3(26.7f, 3.094f, 33.35f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 52, 0 },
    // FenceLamp_05
    { float3(-20.007f, 3.094f, -33.35f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 52, 0 },
    // FenceLamp_06
    { float3(-2.414f, 3.094f, -33.35f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 52, 0 },
    // FenceLamp_07
    { float3(15.179f, 3.094f, -33.35f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 52, 1 },
    // FenceLamp_08
    { float3(32.771f, 3.094f, -33.35f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 53, 0 },
    // FenceLamp_09
    { float3(-43.35f, 3.094f, -16.5f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 53, 4 },
    // FenceLamp_10
    { float3(-43.35f, 3.094f, 1.5f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 57, 4 },
    // FenceLamp_11
    { float3(43.35f, 3.094f, -16.5f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 61, 1 },
    // FenceLamp_12
    { float3(43.35f, 3.094f, 1.5f), 9.0f, float3(13.0f, 8.06f, 3.9f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 62, 0 },
    // Gate_Lamp
    { float3(-37.8f, 3.15f, -34.32f), 9.0f, float3(18.0f, 11.16f, 5.4f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 62, 5 },
    // GuardHut_Inside
    { float3(-34.0f, 2.25f, -33.42f), 3.0f, float3(5.0f, 4.0f, 2.75f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 67, 0 },
    // Yard_Lamp1
    { float3(-31.29f, 5.1f, -3.81f), 14.0f, float3(60.0f, 37.2f, 18.0f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 67, 6 },
    // Yard_Lamp2
    { float3(-37.98f, 5.1f, 1.86f), 14.0f, float3(60.0f, 37.2f, 18.0f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 73, 6 },
    // Plaza_Lamp1
    { float3(-12.6f, 5.1f, -27.8f), 14.0f, float3(60.0f, 37.2f, 18.0f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 79, 1 },
    // Plaza_Lamp2
    { float3(17.4f, 5.1f, -27.8f), 14.0f, float3(60.0f, 37.2f, 18.0f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 80, 3 },
    // Helipad_LightW
    { float3(24.5f, 0.6f, 22.0f), 9.0f, float3(4.0f, 4.4f, 5.0f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 83, 0 },
    // Helipad_LightE
    { float3(39.5f, 0.6f, 22.0f), 9.0f, float3(4.0f, 4.4f, 5.0f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 83, 0 },
};

//! 灯りの光をさえぎる箱の表。灯りごとに、StageLight の m_occluderBoxStart から m_occluderBoxCount 個が並ぶ
static const OccluderBox OCCLUDER_BOXES[OCCLUDER_BOX_COUNT] = {
    // Proto_SnowFence（WorkLamp_01 の光をさえぎる）
    { float3(-43.1f, 0.0f, -25.43f), float3(-39.0f, 2.95f, -25.0f) },
    // Proto_Container（WorkLamp_01 の光をさえぎる）
    { float3(-38.5f, 0.0f, -27.44f), float3(-35.5f, 2.71f, -25.0f) },
    // GuardHut（WorkLamp_01 の光をさえぎる）
    { float3(-35.0f, 0.0f, -34.4f), float3(-33.0f, 2.6f, -32.4f) },
    // Gate_PostE（WorkLamp_01 の光をさえぎる）
    { float3(-38.0f, 0.0f, -34.7f), float3(-37.6f, 3.0f, -34.4f) },
    // Hangar_WallS_E（Hangar_DoorS の光をさえぎる）
    { float3(7.0f, 0.0f, -8.0f), float3(15.3f, 5.5f, -7.1f) },
    // Hangar_WallS_W（Hangar_DoorS の光をさえぎる）
    { float3(-11.3f, 0.0f, -8.0f), float3(-3.0f, 5.5f, -7.1f) },
    // Hangar_WallE（Hangar_DoorS の光をさえぎる）
    { float3(15.3f, 0.0f, -8.0f), float3(16.0f, 5.0f, 12.0f) },
    // Hangar_WallW（Hangar_DoorS の光をさえぎる）
    { float3(-12.0f, 0.0f, -8.0f), float3(-11.3f, 5.0f, 12.0f) },
    // Plaza_TarpDoorE（Hangar_DoorS の光をさえぎる）
    { float3(8.5f, 0.0f, -9.95f), float3(11.1f, 2.0f, -8.85f) },
    // Hangar_CratesSW（Hangar_DoorS の光をさえぎる）
    { float3(-7.4f, 0.0f, -7.1f), float3(-5.0f, 2.0f, -5.9f) },
    // Hangar_WallN_E（Hangar_Inside の光をさえぎる）
    { float3(4.0f, 0.0f, 11.3f), float3(15.3f, 5.0f, 12.0f) },
    // Hangar_WallN_W（Hangar_Inside の光をさえぎる）
    { float3(-11.3f, 0.0f, 11.3f), float3(0.0f, 5.0f, 12.0f) },
    // Hangar_WallE（Hangar_Inside の光をさえぎる）
    { float3(15.3f, 0.0f, -8.0f), float3(16.0f, 5.0f, 12.0f) },
    // Hangar_WallW（Hangar_Inside の光をさえぎる）
    { float3(-12.0f, 0.0f, -8.0f), float3(-11.3f, 5.0f, 12.0f) },
    // Hangar_WallS_E（Hangar_Inside の光をさえぎる）
    { float3(7.0f, 0.0f, -8.0f), float3(15.3f, 5.5f, -7.1f) },
    // Hangar_WallS_W（Hangar_Inside の光をさえぎる）
    { float3(-11.3f, 0.0f, -8.0f), float3(-3.0f, 5.5f, -7.1f) },
    // Hangar_WallE（Hangar_SideDoorE の光をさえぎる）
    { float3(15.3f, 0.0f, -8.0f), float3(16.0f, 5.0f, 12.0f) },
    // Hangar_WallN_E（Hangar_SideDoorE の光をさえぎる）
    { float3(4.0f, 0.0f, 11.3f), float3(15.3f, 5.0f, 12.0f) },
    // Hangar_RackE（Hangar_SideDoorE の光をさえぎる）
    { float3(14.2f, 0.0f, -1.4f), float3(15.3f, 3.1f, 5.8f) },
    // Hangar_Compressor（Hangar_SideDoorE の光をさえぎる）
    { float3(11.2f, 0.0f, 10.3f), float3(13.2f, 1.5f, 11.3f) },
    // Control_LintelS（Control_Door の光をさえぎる）
    { float3(4.0f, 3.0f, 18.0f), float3(8.0f, 4.0f, 18.3f) },
    // Control_WallS_W（Control_Door の光をさえぎる）
    { float3(-1.7f, 0.0f, 18.0f), float3(4.0f, 4.0f, 18.3f) },
    // Control_WallS_E（Control_Door の光をさえぎる）
    { float3(8.0f, 0.0f, 18.0f), float3(13.7f, 4.0f, 18.3f) },
    // Hangar_WallN_E（Control_Door の光をさえぎる）
    { float3(4.0f, 0.0f, 11.3f), float3(15.3f, 5.0f, 12.0f) },
    // Control_WallE（Control_Door の光をさえぎる）
    { float3(13.7f, 0.0f, 18.0f), float3(14.0f, 4.0f, 30.0f) },
    // Control_WallW（Control_Door の光をさえぎる）
    { float3(-2.0f, 0.0f, 18.0f), float3(-1.7f, 4.0f, 30.0f) },
    // Control_WallN（Control_Inside の光をさえぎる）
    { float3(-1.7f, 0.0f, 29.7f), float3(13.7f, 4.0f, 30.0f) },
    // Control_WallE（Control_Inside の光をさえぎる）
    { float3(13.7f, 0.0f, 18.0f), float3(14.0f, 4.0f, 30.0f) },
    // Control_WallW（Control_Inside の光をさえぎる）
    { float3(-2.0f, 0.0f, 18.0f), float3(-1.7f, 4.0f, 30.0f) },
    // Control_WallS_W（Control_Inside の光をさえぎる）
    { float3(-1.7f, 0.0f, 18.0f), float3(4.0f, 4.0f, 18.3f) },
    // Control_WallS_E（Control_Inside の光をさえぎる）
    { float3(8.0f, 0.0f, 18.0f), float3(13.7f, 4.0f, 18.3f) },
    // Control_DataCore（Control_Inside の光をさえぎる）
    { float3(5.25f, 0.0f, 27.3f), float3(6.75f, 1.4f, 28.5f) },
    // Container_C2bc（Maint_Door の光をさえぎる）
    { float3(-25.56f, 0.0f, 6.0f), float3(-23.12f, 2.59f, 12.06f) },
    // Container_C2ac（Maint_Door の光をさえぎる）
    { float3(-28.0f, 0.0f, 6.0f), float3(-25.56f, 2.59f, 12.06f) },
    // Power_Building（Power_Door の光をさえぎる）
    { float3(28.0f, 0.0f, -18.3f), float3(38.3f, 4.4f, -9.7f) },
    // Power_Transformer1（Power_Door の光をさえぎる）
    { float3(24.4f, 0.0f, -16.8f), float3(25.9f, 2.2f, -14.4f) },
    // Power_Transformer2（Power_Door の光をさえぎる）
    { float3(24.4f, 0.0f, -12.8f), float3(25.9f, 2.2f, -10.4f) },
    // Power_DistBox（Power_Door の光をさえぎる）
    { float3(24.4f, 0.0f, -8.6f), float3(25.4f, 1.6f, -7.6f) },
    // East_Generator（Walkway_Lamp の光をさえぎる）
    { float3(27.75f, 0.0f, -0.6f), float3(30.25f, 2.05f, 0.6f) },
    // Maint_Body（TowerW_Flood の光をさえぎる）
    { float3(-36.0f, 0.0f, 18.9f), float3(-22.0f, 5.0f, 30.0f) },
    // Container_C1bc（TowerW_Flood の光をさえぎる）
    { float3(-34.44f, 0.0f, 6.0f), float3(-32.0f, 5.18f, 12.06f) },
    // Container_C0c（TowerW_Flood の光をさえぎる）
    { float3(-42.44f, 0.0f, 6.0f), float3(-40.0f, 2.59f, 12.06f) },
    // Container_C1ac（TowerW_Flood の光をさえぎる）
    { float3(-36.88f, 0.0f, 6.0f), float3(-34.44f, 2.59f, 12.06f) },
    // Container_C2ac（TowerW_Flood の光をさえぎる）
    { float3(-28.0f, 0.0f, 6.0f), float3(-25.56f, 2.59f, 12.06f) },
    // Container_C2bc（TowerW_Flood の光をさえぎる）
    { float3(-25.56f, 0.0f, 6.0f), float3(-23.12f, 2.59f, 12.06f) },
    // Maint_Body（FenceLamp_01 の光をさえぎる）
    { float3(-36.0f, 0.0f, 18.9f), float3(-22.0f, 5.0f, 30.0f) },
    // Control_WallN（FenceLamp_02 の光をさえぎる）
    { float3(-1.7f, 0.0f, 29.7f), float3(13.7f, 4.0f, 30.0f) },
    // Control_WallW（FenceLamp_02 の光をさえぎる）
    { float3(-2.0f, 0.0f, 18.0f), float3(-1.7f, 4.0f, 30.0f) },
    // Control_WallN（FenceLamp_03 の光をさえぎる）
    { float3(-1.7f, 0.0f, 29.7f), float3(13.7f, 4.0f, 30.0f) },
    // Control_WallE（FenceLamp_03 の光をさえぎる）
    { float3(13.7f, 0.0f, 18.0f), float3(14.0f, 4.0f, 30.0f) },
    // Control_ServerRack（FenceLamp_03 の光をさえぎる）
    { float3(12.7f, 0.0f, 21.0f), float3(13.7f, 2.0f, 27.0f) },
    // Control_DataCore（FenceLamp_03 の光をさえぎる）
    { float3(5.25f, 0.0f, 27.3f), float3(6.75f, 1.4f, 28.5f) },
    // Road_Crates1（FenceLamp_07 の光をさえぎる）
    { float3(11.4f, 0.0f, -29.05f), float3(12.6f, 1.7f, -28.05f) },
    // Container_C0a（FenceLamp_09 の光をさえぎる）
    { float3(-42.44f, 0.0f, -13.5f), float3(-40.0f, 2.59f, -7.44f) },
    // Container_C1aa（FenceLamp_09 の光をさえぎる）
    { float3(-36.88f, 0.0f, -13.5f), float3(-34.44f, 5.18f, -7.44f) },
    // Proto_SnowFence（FenceLamp_09 の光をさえぎる）
    { float3(-43.1f, 0.0f, -25.43f), float3(-39.0f, 2.95f, -25.0f) },
    // Entry_Crates2（FenceLamp_09 の光をさえぎる）
    { float3(-35.7f, 0.0f, -15.9f), float3(-33.3f, 1.7f, -14.9f) },
    // Container_C0c（FenceLamp_10 の光をさえぎる）
    { float3(-42.44f, 0.0f, 6.0f), float3(-40.0f, 2.59f, 12.06f) },
    // Container_C1ab（FenceLamp_10 の光をさえぎる）
    { float3(-36.88f, 0.0f, -4.0f), float3(-34.44f, 2.59f, 2.06f) },
    // Container_C1ac（FenceLamp_10 の光をさえぎる）
    { float3(-36.88f, 0.0f, 6.0f), float3(-34.44f, 2.59f, 12.06f) },
    // Container_C1bb（FenceLamp_10 の光をさえぎる）
    { float3(-34.44f, 0.0f, -4.0f), float3(-32.0f, 2.59f, 2.06f) },
    // Power_Building（FenceLamp_11 の光をさえぎる）
    { float3(28.0f, 0.0f, -18.3f), float3(38.3f, 4.4f, -9.7f) },
    // Gate_PostE（Gate_Lamp の光をさえぎる）
    { float3(-38.0f, 0.0f, -34.7f), float3(-37.6f, 3.0f, -34.4f) },
    // GuardHut（Gate_Lamp の光をさえぎる）
    { float3(-35.0f, 0.0f, -34.4f), float3(-33.0f, 2.6f, -32.4f) },
    // Proto_Container（Gate_Lamp の光をさえぎる）
    { float3(-38.5f, 0.0f, -27.44f), float3(-35.5f, 2.71f, -25.0f) },
    // Proto_SnowFence（Gate_Lamp の光をさえぎる）
    { float3(-43.1f, 0.0f, -25.43f), float3(-39.0f, 2.95f, -25.0f) },
    // Gate_PostW（Gate_Lamp の光をさえぎる）
    { float3(-44.4f, 0.0f, -34.7f), float3(-44.0f, 3.0f, -34.4f) },
    // Container_C1bb（Yard_Lamp1 の光をさえぎる）
    { float3(-34.44f, 0.0f, -4.0f), float3(-32.0f, 2.59f, 2.06f) },
    // Container_C1aa（Yard_Lamp1 の光をさえぎる）
    { float3(-36.88f, 0.0f, -13.5f), float3(-34.44f, 5.18f, -7.44f) },
    // Container_C2aa（Yard_Lamp1 の光をさえぎる）
    { float3(-28.0f, 0.0f, -13.5f), float3(-25.56f, 5.18f, -7.44f) },
    // Container_C1ab（Yard_Lamp1 の光をさえぎる）
    { float3(-36.88f, 0.0f, -4.0f), float3(-34.44f, 2.59f, 2.06f) },
    // Container_C2bb（Yard_Lamp1 の光をさえぎる）
    { float3(-25.56f, 0.0f, -4.0f), float3(-23.12f, 5.18f, 2.06f) },
    // Container_C2ab（Yard_Lamp1 の光をさえぎる）
    { float3(-28.0f, 0.0f, -4.0f), float3(-25.56f, 2.59f, 2.06f) },
    // Container_C1ab（Yard_Lamp2 の光をさえぎる）
    { float3(-36.88f, 0.0f, -4.0f), float3(-34.44f, 2.59f, 2.06f) },
    // Container_C1bc（Yard_Lamp2 の光をさえぎる）
    { float3(-34.44f, 0.0f, 6.0f), float3(-32.0f, 5.18f, 12.06f) },
    // Container_C1bb（Yard_Lamp2 の光をさえぎる）
    { float3(-34.44f, 0.0f, -4.0f), float3(-32.0f, 2.59f, 2.06f) },
    // Container_C1ac（Yard_Lamp2 の光をさえぎる）
    { float3(-36.88f, 0.0f, 6.0f), float3(-34.44f, 2.59f, 12.06f) },
    // Container_C0c（Yard_Lamp2 の光をさえぎる）
    { float3(-42.44f, 0.0f, 6.0f), float3(-40.0f, 2.59f, 12.06f) },
    // Container_C1aa（Yard_Lamp2 の光をさえぎる）
    { float3(-36.88f, 0.0f, -13.5f), float3(-34.44f, 5.18f, -7.44f) },
    // Plaza_Generator（Plaza_Lamp1 の光をさえぎる）
    { float3(-8.85f, 0.0f, -15.9f), float3(-6.35f, 2.05f, -14.7f) },
    // Road_Crates1（Plaza_Lamp2 の光をさえぎる）
    { float3(11.4f, 0.0f, -29.05f), float3(12.6f, 1.7f, -28.05f) },
    // Plaza_FuelTank（Plaza_Lamp2 の光をさえぎる）
    { float3(2.8f, 0.0f, -21.1f), float3(7.2f, 2.1f, -19.3f) },
    // Power_Transformer1（Plaza_Lamp2 の光をさえぎる）
    { float3(24.4f, 0.0f, -16.8f), float3(25.9f, 2.2f, -14.4f) },
};

// clang-format on
// </generated-stage-lights>

//!@}

//----------------------------------------------------------------------------
//! sRGB の値をリニアの値へ変換する
//! @param  [in] srgbColor sRGB の色。0.0〜1.0 の範囲外の値は、0.0〜1.0 に収めてから変換する
//! @return リニアの色（0.0〜1.0）
//! @detail sRGB の規格（IEC 61966-2-1）の式です。0.04045 未満は直線、0.04045 以上は 2.4 乗の曲線で変換します。
//----------------------------------------------------------------------------
float3 ConvertSrgbToLinear(float3 srgbColor)
{
    const float3 color = saturate(srgbColor);

    return lerp(color / 12.92f, pow((color + 0.055f) / 1.055f, 2.4f), step(0.04045f, color));
}

//----------------------------------------------------------------------------
//! リニアの値を sRGB の値へ変換する
//! @param  [in] linearColor リニアの色。0.0〜1.0 の範囲外の値は、0.0〜1.0 に収めてから変換する
//! @return sRGB の色（0.0〜1.0）
//! @detail sRGB の規格（IEC 61966-2-1）の式です。0.0031308 未満は直線、0.0031308 以上は 1/2.4 乗の曲線で変換します。
//----------------------------------------------------------------------------
float3 ConvertLinearToSrgb(float3 linearColor)
{
    const float3 color = saturate(linearColor);

    return lerp(color * 12.92f, 1.055f * pow(color, 1.0f / 2.4f) - 0.055f, step(0.0031308f, color));
}

//----------------------------------------------------------------------------
//! 上限のないリニアの輝度を、0.0〜1.0 の範囲へ収める
//! @param  [in] radiance リニアの輝度（0.0 以上）
//! @return 0.0〜1.0 に収めたリニアの色
//! @detail Narkowicz による ACES フィルムカーブの近似式です。明るい部分が白飛びせず、なめらかに 1.0 へ近づきます。
//!         係数の名前 a〜e は、Narkowicz の式の表記に合わせています。
//----------------------------------------------------------------------------
float3 ApplyAcesTonemap(float3 radiance)
{
    const float a = 2.51f;
    const float b = 0.03f;
    const float c = 2.43f;
    const float d = 0.59f;
    const float e = 0.14f;

    return saturate((radiance * (a * radiance + b)) / (radiance * (c * radiance + d) + e));
}

//----------------------------------------------------------------------------
//! リニアの輝度を、画面に出す表示値へ変換する
//! @param  [in] radiance   リニアの輝度（0.0 以上）
//! @param  [in] exposureEv 露出（EV）。1.0 増えるごとに明るさが 2 倍になる
//! @return sRGB の表示値（0.0〜1.0）
//----------------------------------------------------------------------------
float3 ConvertToDisplay(float3 radiance, float exposureEv)
{
    return ConvertLinearToSrgb(ApplyAcesTonemap(radiance * exp2(exposureEv)));
}

//----------------------------------------------------------------------------
//! GGX の法線分布関数 D を計算する
//! @param  [in] NdotH     法線とハーフベクトルの内積（0.0〜1.0）
//! @param  [in] roughness 粗さ（MIN_ROUGHNESS〜1.0）
//! @return 法線がハーフベクトルと同じ向きの微小面の分布密度。粗さが小さいほど、NdotH が 1.0 の付近で 1.0 を超える大きな値になる
//----------------------------------------------------------------------------
float ComputeGgxDistribution(float NdotH, float roughness)
{
    const float alpha        = roughness * roughness;
    const float alphaSquared = alpha * alpha;
    const float denominator  = NdotH * NdotH * (alphaSquared - 1.0f) + 1.0f;

    return alphaSquared / max(PI * denominator * denominator, 1e-7f);
}

//----------------------------------------------------------------------------
//! Schlick-GGX の幾何減衰を、1 つの向きについて計算する
//! @param  [in] NdotX 法線と、光または視線の向きとの内積（0.0〜1.0）
//! @param  [in] k     粗さから求めた係数
//! @return 微小面どうしにさえぎられずに残る光の割合（0.0〜1.0）
//----------------------------------------------------------------------------
float ComputeSchlickGgxGeometry(float NdotX, float k)
{
    return NdotX / max(NdotX * (1.0f - k) + k, 1e-7f);
}

//----------------------------------------------------------------------------
//! Smith の幾何減衰 G を計算する
//! @param  [in] NdotV     法線と視線の向きの内積（0.0〜1.0）
//! @param  [in] NdotL     法線と光の向きの内積（0.0〜1.0）
//! @param  [in] roughness 粗さ（MIN_ROUGHNESS〜1.0）
//! @return 入る光と出る光の両方について、さえぎられずに残る光の割合（0.0〜1.0）
//! @detail 係数 k は直接光用の (roughness + 1)^2 / 8 です。
//----------------------------------------------------------------------------
float ComputeSmithGeometry(float NdotV, float NdotL, float roughness)
{
    const float roughnessPlusOne = roughness + 1.0f;
    const float k                = (roughnessPlusOne * roughnessPlusOne) / 8.0f;

    return ComputeSchlickGgxGeometry(NdotV, k) * ComputeSchlickGgxGeometry(NdotL, k);
}

//----------------------------------------------------------------------------
//! Schlick の近似でフレネル反射率 F を計算する
//! @param  [in] cosTheta ハーフベクトルと視線の向きの内積（0.0〜1.0）
//! @param  [in] F0       垂直入射での反射率
//! @return 鏡面反射になる光の割合
//----------------------------------------------------------------------------
float3 ComputeSchlickFresnel(float cosTheta, float3 F0)
{
    return F0 + (1.0f - F0) * pow(saturate(1.0f - cosTheta), 5.0f);
}

//----------------------------------------------------------------------------
//! 1 つの光について、Cook-Torrance の反射率と NdotL の積を計算する
//! @param  [in] N         正規化された法線
//! @param  [in] V         正規化された、面からカメラへの向き
//! @param  [in] L         正規化された、面から光源への向き
//! @param  [in] albedo    基本色（リニア）
//! @param  [in] metallic  金属度（0.0〜1.0）
//! @param  [in] roughness 粗さ（MIN_ROUGHNESS〜1.0）
//! @param  [in] F0        垂直入射での反射率
//! @return 光の色と強さを掛けると、カメラへ向かう輝度になる値。光が面の裏側にある場合は 0.0
//! @detail 拡散反射は Lambert、鏡面反射は D・G・F の積です。金属は拡散反射を持ちません。
//----------------------------------------------------------------------------
float3 EvaluateCookTorrance(float3 N, float3 V, float3 L, float3 albedo, float metallic, float roughness, float3 F0)
{
    const float NdotL = saturate(dot(N, L));

    float3 reflectance = float3(0.0f, 0.0f, 0.0f);

    // V と L が正反対の場合に H の正規化が 0 除算になるため、光が当たる面だけを計算する
    // 関数の途中で return すると、最適化なしのコンパイル（Debug ビルド）で警告 X4000 が出るため、return は最後の 1 か所にまとめる
    if(NdotL > 0.0f) {
        const float3 H     = normalize(V + L);
        const float  NdotV = saturate(dot(N, V));
        const float  NdotH = saturate(dot(N, H));
        const float  HdotV = saturate(dot(H, V));

        const float  D = ComputeGgxDistribution(NdotH, roughness);
        const float  G = ComputeSmithGeometry(NdotV, NdotL, roughness);
        const float3 F = ComputeSchlickFresnel(HdotV, F0);

        const float3 specular = (D * G) * F / max(4.0f * NdotV * NdotL, 1e-4f);

        // F は鏡面反射になる光の割合のため、拡散反射になるのは残りの (1 - F)
        const float3 diffuseRatio = (1.0f - F) * (1.0f - metallic);

        reflectance = (diffuseRatio * albedo / PI + specular) * NdotL;
    }

    return reflectance;
}

//----------------------------------------------------------------------------
//! 灯りの光が、距離と傘でどれだけ弱まるかを計算する
//! @param  [in] light                STAGE_LIGHTS の 1 つ。m_radius・m_coneInnerCos・m_coneOuterCos を読み出す
//! @param  [in] lightDistanceSquared 面から灯りまでの距離の 2 乗（平方メートル）
//! @param  [in] coneCos              灯りから面への向きと、光の軸の向きの内積（-1.0〜1.0）
//! @return 灯りの色に掛ける割合（0.0〜1.0）
//! @detail 距離の減衰は Karis の式で、距離の 2 乗に反比例し、窓関数によって light.m_radius でちょうど 0.0 になります。
//!         分母に +1.0 を足して、灯りのすぐ近くで値が無限に大きくならないようにしています。
//!         傘の減衰は glTF の KHR_lights_punctual の式で、内側と外側のコサインの間を線形に補間して 2 乗します。
//!         全方向を照らす灯りは、内側に -1.0、外側に -2.0 が入っていて、傘の減衰の割合（coneFalloff）がどの向きでも 1.0 になります。
//----------------------------------------------------------------------------
float ComputeLightAttenuation(StageLight light, float lightDistanceSquared, float coneCos)
{
    const float radiusRatioSquared = lightDistanceSquared / (light.m_radius * light.m_radius);
    const float window             = saturate(1.0f - radiusRatioSquared * radiusRatioSquared);
    const float distanceFalloff    = (window * window) / (lightDistanceSquared + 1.0f);
    const float coneRatio          = saturate((coneCos - light.m_coneOuterCos) / (light.m_coneInnerCos - light.m_coneOuterCos));
    const float coneFalloff        = coneRatio * coneRatio;

    return distanceFalloff * coneFalloff;
}

//----------------------------------------------------------------------------
//! 面から光源までの線分が、軸に平行な箱にさえぎられるかを調べる
//! @param  [in] segmentStart 線分の始点。光が当たるかを調べる面から、法線の向きへ離した位置（ワールド空間、メートル）
//! @param  [in] toSegmentEnd 線分の始点から終点（光源の位置）へのベクトル。正規化していない値を渡す
//! @param  [in] boxMin       箱の、x・y・z が最小の角（ワールド空間、メートル）
//! @param  [in] boxMax       箱の、x・y・z が最大の角（ワールド空間、メートル）
//! @retval true  線分が、箱の外から箱の中へ入る
//! @retval false 線分が箱を通らない。始点が箱の中にある場合も false
//! @detail スラブ法です。x・y・z の軸ごとに、線分が箱の 2 枚の面の間を通る区間を求めます。
//!         3 つの軸の区間が重なっていれば、線分は箱の中を通ります。
//!         区間は、始点を 0.0、終点を 1.0 とする割合で表します。
//!         始点が箱の面の上にある場合は、小数の丸めで true と false のどちらにもなるため、始点を面から離して渡してください。
//!         始点が箱の中にある場合を false にするのは、箱が当たり判定の箱で、囲んだ物の形より大きいためです。
//!         箱の中にある表面（トラックの荷台、波板の谷など）は、その表面を囲む箱にはさえぎられない扱いにします。
//----------------------------------------------------------------------------
bool IsSegmentBlockedByBox(float3 segmentStart, float3 toSegmentEnd, float3 boxMin, float3 boxMax)
{
    // 軸に垂直な線分は、その軸の成分が 0.0 になり、割り算が 0 除算になるため、ごく小さい値に置き換える
    const float3 minimumComponent = float3(1e-6f, 1e-6f, 1e-6f);
    const float3 direction        = (abs(toSegmentEnd) < minimumComponent) ? minimumComponent : toSegmentEnd;

    const float3 minFaceRatios = (boxMin - segmentStart) / direction;
    const float3 maxFaceRatios = (boxMax - segmentStart) / direction;
    const float3 enterRatios   = min(minFaceRatios, maxFaceRatios);
    const float3 exitRatios    = max(minFaceRatios, maxFaceRatios);

    // 3 つの軸の区間が重なる範囲は、最も遅く入る割合から、最も早く出る割合まで
    const float enterRatio = max(max(enterRatios.x, enterRatios.y), enterRatios.z);
    const float exitRatio  = min(min(exitRatios.x, exitRatios.y), exitRatios.z);

    // enterRatio が 0.0 以下の場合は、始点が箱の中にあるか、箱が線分の後ろにある
    // enterRatio が exitRatio 以上の場合は、3 つの軸の区間が重ならず、線分が箱の横を通りすぎる
    // enterRatio が 1.0 以上の場合は、箱が光源より遠くにある
    return (0.0f < enterRatio) && (enterRatio < exitRatio) && (enterRatio < 1.0f);
}

//----------------------------------------------------------------------------
//! 1 画素の表示色を計算する
//! @param  [in] input 頂点ステージで生成され、ラスタライザで補間された頂点データ
//! @return [xyz_]: sRGB の表示値（露出・トーンマップ・霧を適用済み）   [___w]: 基本色のアルファ
//! @detail 月の光とステージの灯りを Cook-Torrance で計算し、半球ライティングの環境光と自己発光色を足して表示値へ変換します。
//!         最後に、カメラからの距離に応じて霧の色を混ぜます。
//!         定数バッファーは renderer.h の MATERIAL と LIGHT、CEnvironmentCube.cpp の CBCamera と CBEnv、
//!         CPbrMaterial.cpp の CBPbrMaterial に対応します。
//----------------------------------------------------------------------------
// clang-format off
float4 main(VertexOutput input) : SV_Target0
// clang-format on
{
    // 距離は霧の計算でも使うため、normalize ではなく長さで割る。max の下限は、カメラと面の位置が一致したときの 0 除算を避ける値
    const float3 toCamera     = m_cameraPosition.xyz - input.m_worldPosition;
    const float  viewDistance = length(toCamera);
    const float3 V            = toCamera / max(viewDistance, 1e-6f);

    float3 N = normalize(input.m_worldNormal);

    // 裏面を描く場合は法線が視線と逆向きになり、そのままでは真っ黒になるため反転する
    if(dot(N, V) < 0.0f) {
        N = -N;
    }

    //--------------------------------------------------------------
    // 光の計算はリニアの色と決まった範囲の値を前提にするため、材質の値を先にそろえる
    //--------------------------------------------------------------
    float4 baseColor       = float4(m_pbrAlbedo, 1.0f);
    float  vertexOcclusion = 1.0f;

    if(m_isMaterialColorUsed != 0) {
        baseColor   *= m_material.m_diffuse;
        baseColor.a *= input.m_diffuse.a;

        // 頂点カラーの RGB には、物の足もとと波板の谷の暗がりが入っている
        // 基本色に掛けると直接光まで暗くなり、基本色に陰影を描き込んだのと同じになるため、環境光だけを弱める値として読み出す
        // 3 成分には同じ値が入っているため、平均を使う
        vertexOcclusion = dot(input.m_diffuse.rgb, float3(1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f));
    }
    if(m_isAlbedoTextureUsed != 0 && m_material.m_isTextureEnabled) {
        const float4 texel = albedoTexture.Sample(anisotropicWrapSampler, input.m_texcoord);

        // テクスチャは UNORM 形式で作られており、Sample で読み出した値は sRGB のままのため、リニアへ変換する
        baseColor.rgb *= ConvertSrgbToLinear(texel.rgb);
        baseColor.a   *= texel.a;
    }

    const float3 albedo           = baseColor.rgb;
    const float  metallic         = saturate(m_pbrMetallic);
    const float  roughness        = clamp(m_pbrRoughness, MIN_ROUGHNESS, 1.0f);
    const float  ambientOcclusion = saturate(m_pbrAmbientOcclusion * vertexOcclusion);

    // 金属は基本色がそのまま反射率になる（メタリックワークフローの定義）
    const float3 automaticF0 = lerp(float3(DIELECTRIC_F0, DIELECTRIC_F0, DIELECTRIC_F0), albedo, metallic);
    const float3 F0          = (m_pbrF0Mode != 0) ? saturate(m_pbrF0) : automaticF0;

    //--------------------------------------------------------------
    // 環境光を暗くした分、面の向きによる明るさの差を月の光（平行光源）で作る
    //--------------------------------------------------------------
    float3 radiance = float3(0.0f, 0.0f, 0.0f);

    if(m_light.m_isEnabled) {
        const float3 L = normalize(-m_light.m_direction.xyz);

        radiance += EvaluateCookTorrance(N, V, L, albedo, metallic, roughness, F0) * m_light.m_diffuse.rgb * MOON_INTENSITY_SCALE;
    }

    //--------------------------------------------------------------
    // 影を描けないため、半球ライティングの環境光で面の向きごとに明るさと色を変える
    //--------------------------------------------------------------
    // 一定の環境光では、面の向きが違っても同じ明るさになり、形が平らに見える
    // 上を向いた面ほど空の色、下を向いた面ほど地面の色にする
    const float  skyWeight   = N.y * 0.5f + 0.5f;
    const float3 ambientTint = lerp(GROUND_AMBIENT_TINT, SKY_AMBIENT_TINT, skyWeight);

    // 金属は拡散反射を持たないため、環境光の拡散反射も (1 - metallic) で弱める
    radiance += albedo * m_light.m_ambient.rgb * ambientTint * (ambientOcclusion * (1.0f - metallic));

    //--------------------------------------------------------------
    // ステージのモデルの灯りから光が出ているように、同じ位置に傘つきの点光源を置く
    //--------------------------------------------------------------
    // HACK: エンジンには stage.json を読み込む仕組みがないため、灯りの位置と色、光をさえぎる箱を、定数の表（STAGE_LIGHTS、OCCLUDER_BOXES）で持っている
    //       エンジンで灯りを読み込めるようになったら、定数バッファーの配列から読み出す形へ変える
    // 影を描く仕組みがないため、灯りの光をさえぎる物として、灯りごとに選んだ箱（壁やコンテナなど、敵の視線もさえぎる物）だけを調べる
    // 向きが軸に平行でない物と、上端が 1m より低い物は箱に入れていないため、灯りの光に対して影を落とさない
    // 箱の面の上にある表面は、面の位置を始点にすると小数の丸めでさえぎられる扱いになることがあるため、始点を法線の向きへ離して箱の外から調べる
    const float3 shadowStart = input.m_worldPosition + N * LIGHT_SHADOW_NORMAL_OFFSET;

    // 光が届かない灯りの計算を分岐で飛ばせるように、ループを展開せずにコンパイルさせる [loop] を付ける（灯りが 34 個のときに確かめた限りでは、付けなくても同じ命令になる）
    [loop] for(int lightIndex = 0; lightIndex < STAGE_LIGHT_COUNT; ++lightIndex)
    {
        const StageLight light                = STAGE_LIGHTS[lightIndex];
        const float3     toLight              = light.m_position - input.m_worldPosition;
        const float      lightDistanceSquared = dot(toLight, toLight);

        // ほとんどの画素は、ほとんどの灯りの光が届く距離の外にある。届かない灯りは、残りの計算を全部飛ばす
        if(lightDistanceSquared < light.m_radius * light.m_radius) {
            // 距離の 2 乗は減衰の計算でも使うため、normalize ではなく rsqrt で正規化する。max の下限は、灯りと面の位置が一致したときの 0 除算を避ける値
            const float3 lightL      = toLight * rsqrt(max(lightDistanceSquared, 1e-8f));
            const float  attenuation = ComputeLightAttenuation(light, lightDistanceSquared, dot(-lightL, light.m_direction));

            // 傘の外側にある面と、法線が灯りと反対の側を向いた面は、箱を調べても結果が 0.0 のまま変わらないため飛ばす
            if(attenuation > 0.0f && dot(N, lightL) > 0.0f) {
                const float3 shadowStartToLight = light.m_position - shadowStart;

                bool isLightBlocked = false;

                // 回数を light.m_occluderBoxCount にすると、fxc の最適化ありのコンパイルで警告 X3557 が出て、警告をエラーにする //WX では失敗するため、回数は定数にして、使う箱かどうかを中で比べる
                for(int boxOffset = 0; boxOffset < MAX_OCCLUDER_BOXES_PER_LIGHT; ++boxOffset) {
                    // 使わない箱の回でも表を読むため、番号が表の終わりを越えないように収める
                    const int         boxIndex  = min(light.m_occluderBoxStart + boxOffset, OCCLUDER_BOX_COUNT - 1);
                    const OccluderBox box       = OCCLUDER_BOXES[boxIndex];
                    const bool        isBoxUsed = boxOffset < light.m_occluderBoxCount;

                    if(isBoxUsed && IsSegmentBlockedByBox(shadowStart, shadowStartToLight, box.m_min, box.m_max)) {
                        isLightBlocked = true;
                    }
                }

                if(!isLightBlocked) {
                    radiance += EvaluateCookTorrance(N, V, lightL, albedo, metallic, roughness, F0) * light.m_color * attenuation;
                }
            }
        }
    }

    //--------------------------------------------------------------
    // 背景と同じ表示値の空間で霧を混ぜるため、霧より先に輝度を表示値へ変換する
    //--------------------------------------------------------------
    // 自己発光色は光が当たらない面でも見える輝度のため、光源ごとの計算とは別に足す
    radiance += m_material.m_emission.rgb;

    const float3 displayColor = ConvertToDisplay(radiance, m_exposureEv);

    // 背景はトーンマップを通らない表示値で塗りつぶされるため、霧も表示値で混ぜて、遠くの色を背景の色へ正確に近づける
    const float fogAmount = saturate((viewDistance - FOG_START_DISTANCE) / (FOG_END_DISTANCE - FOG_START_DISTANCE)) * FOG_MAX_AMOUNT;

    return float4(lerp(displayColor, FOG_COLOR, fogAmount), baseColor.a);
}
