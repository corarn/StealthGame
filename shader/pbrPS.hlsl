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

    //! 0 以外の場合は自己発光色に [t1] のテクスチャを掛ける
    int m_isEmissiveTextureUsed;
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

//! [t1]: 自己発光のテクスチャ。看板の文字や機械の画面の形が入っている。UNORM 形式のため、読み出した値は sRGB の値のまま
Texture2D<float4> emissiveTexture : register(t1);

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

//! 霧の色（リニアの輝度）。PostProcess.cpp の SKY_RADIANCE（下書きの画面を塗りつぶす夜空の色）と同じ値にする
//! 星が見える暗い夜空にするため、前の表示値 (0.10, 0.18, 0.55) より暗い青にした
static const float3 FOG_COLOR = float3(0.0040f, 0.0070f, 0.0200f);

//! この不透明度より低いピクセルは描かない。金網の目や水たまりの外側を、テクスチャの透明度で切り抜くため
//! glTF の alphaCutoff の既定値で、手本（Forward.hlsl の clip）と同じ 0.5
static const float ALPHA_CUTOFF = 0.5f;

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
static const int STAGE_LIGHT_COUNT = 28;

//! 灯りの光をさえぎる箱の数。2 つの灯りについて同じ箱を調べる場合は、表に 2 回入っている。箱が 1 つもない場合は 1
static const int OCCLUDER_BOX_COUNT = 168;

//! 灯り 1 つについて調べる箱の数の上限。箱を調べるループの回数は、どの灯りでもこの値になる
static const int MAX_OCCLUDER_BOXES_PER_LIGHT = 6;

//! ステージの灯りの表。並びは StageLight のメンバーの順
static const StageLight STAGE_LIGHTS[STAGE_LIGHT_COUNT] = {
    // ExitSign_01
    { float3(-43.6f, 2.35f, 31.0f), 4.5f, float3(0.6f, 3.0f, 1.35f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 0, 6 },
    // Flood_01
    { float3(10.0f, 6.585f, -0.546f), 28.0f, float3(66.5f, 67.9f, 70.0f), 0.9272f, float3(0.0f, -0.766f, -0.6428f), 0.829f, 6, 6 },
    // WallLamp_01
    { float3(35.14f, 4.08f, 7.0f), 9.0f, float3(7.2f, 6.88f, 5.76f), 0.766f, float3(0.4512f, -0.8924f, 0.0f), 0.4226f, 12, 6 },
    // WallLamp_02
    { float3(-0.14f, 2.98f, 22.0f), 8.0f, float3(9.0f, 5.58f, 2.25f), 0.766f, float3(-0.4512f, -0.8924f, 0.0f), 0.4226f, 18, 6 },
    // Fluor_01
    { float3(10.0f, 5.17f, 3.5f), 8.5f, float3(9.84f, 11.4f, 10.56f), 0.7071f, float3(0.0f, -1.0f, 0.0f), 0.309f, 24, 6 },
    // Fluor_02
    { float3(5.0f, 5.17f, 12.0f), 8.5f, float3(9.84f, 11.4f, 10.56f), 0.7071f, float3(0.0f, -1.0f, 0.0f), 0.309f, 30, 6 },
    // Fluor_03
    { float3(15.0f, 5.17f, 12.0f), 8.5f, float3(9.84f, 11.4f, 10.56f), 0.7071f, float3(0.0f, -1.0f, 0.0f), 0.309f, 36, 6 },
    // Fluor_04
    { float3(11.0f, 5.17f, 21.0f), 8.5f, float3(9.84f, 11.4f, 10.56f), 0.7071f, float3(0.0f, -1.0f, 0.0f), 0.309f, 42, 6 },
    // Fluor_05
    { float3(18.5f, 5.17f, 21.0f), 8.5f, float3(9.84f, 11.4f, 10.56f), 0.7071f, float3(0.0f, -1.0f, 0.0f), 0.309f, 48, 6 },
    // Panel_01
    { float3(24.0f, 4.52f, 6.0f), 7.0f, float3(7.38f, 8.55f, 7.92f), 0.6428f, float3(0.0f, -1.0f, 0.0f), 0.2588f, 54, 6 },
    // Panel_02
    { float3(24.0f, 4.52f, 14.0f), 7.0f, float3(7.38f, 8.55f, 7.92f), 0.6428f, float3(0.0f, -1.0f, 0.0f), 0.2588f, 60, 6 },
    // Panel_03
    { float3(24.0f, 4.52f, 22.0f), 7.0f, float3(7.38f, 8.55f, 7.92f), 0.6428f, float3(0.0f, -1.0f, 0.0f), 0.2588f, 66, 6 },
    // Panel_04
    { float3(30.5f, 4.52f, 4.0f), 7.0f, float3(8.2f, 9.5f, 8.8f), 0.6428f, float3(0.0f, -1.0f, 0.0f), 0.2588f, 72, 6 },
    // Panel_05
    { float3(30.5f, 4.52f, 11.5f), 7.0f, float3(4.92f, 5.7f, 5.28f), 0.6428f, float3(0.0f, -1.0f, 0.0f), 0.2588f, 78, 6 },
    // Server_01
    { float3(28.4f, 4.52f, 22.6f), 6.0f, float3(2.0f, 3.0f, 5.0f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 84, 6 },
    // Server_02
    { float3(32.6f, 4.52f, 18.6f), 6.0f, float3(2.0f, 3.0f, 5.0f), -1.0f, float3(0.0f, -1.0f, 0.0f), -2.0f, 90, 6 },
    // Sodium_01
    { float3(-24.6f, 5.9f, -19.73f), 15.0f, float3(30.0f, 18.6f, 7.5f), 0.848f, float3(0.0f, -1.0f, 0.0f), 0.5736f, 96, 6 },
    // Sodium_02
    { float3(-33.0f, 5.9f, -10.47f), 15.0f, float3(30.0f, 18.6f, 7.5f), 0.848f, float3(0.0f, -1.0f, 0.0f), 0.5736f, 102, 6 },
    // Sodium_03
    { float3(-13.5f, 5.9f, -10.47f), 15.0f, float3(30.0f, 18.6f, 7.5f), 0.848f, float3(0.0f, -1.0f, 0.0f), 0.5736f, 108, 6 },
    // WallLamp_03
    { float3(34.76f, 2.33f, -29.35f), 8.0f, float3(8.0f, 6.0f, 3.6f), 0.766f, float3(-0.4512f, -0.8924f, 0.0f), 0.4226f, 114, 6 },
    // Flood_02
    { float3(1.453f, 8.97f, -32.081f), 28.0f, float3(66.5f, 67.9f, 70.0f), 0.9272f, float3(0.5695f, -0.5f, 0.6524f), 0.829f, 120, 6 },
    // Flood_03
    { float3(42.7f, 8.97f, -32.127f), 28.0f, float3(66.5f, 67.9f, 70.0f), 0.9272f, float3(-0.629f, -0.5f, 0.5953f), 0.829f, 126, 6 },
    // Flood_04
    { float3(30.634f, 8.958f, -3.575f), 28.0f, float3(66.5f, 67.9f, 70.0f), 0.9272f, float3(-0.4398f, -0.5736f, -0.6911f), 0.829f, 132, 6 },
    // Sodium_04
    { float3(8.0f, 5.9f, 28.93f), 15.0f, float3(30.0f, 18.6f, 7.5f), 0.848f, float3(0.0f, -1.0f, 0.0f), 0.5736f, 138, 6 },
    // Sodium_05
    { float3(30.0f, 5.9f, 28.93f), 15.0f, float3(30.0f, 18.6f, 7.5f), 0.848f, float3(0.0f, -1.0f, 0.0f), 0.5736f, 144, 6 },
    // Searchlight_01
    { float3(-8.822f, 9.847f, 28.59f), 32.0f, float3(81.0f, 85.5f, 90.0f), 0.9945f, float3(-0.4735f, -0.342f, -0.8117f), 0.9848f, 150, 6 },
    // Sodium_06
    { float3(-22.5f, 5.9f, 13.97f), 15.0f, float3(30.0f, 18.6f, 7.5f), 0.848f, float3(0.0f, -1.0f, 0.0f), 0.5736f, 156, 6 },
    // Sodium_07
    { float3(-10.47f, 5.9f, 22.5f), 15.0f, float3(30.0f, 18.6f, 7.5f), 0.848f, float3(0.0f, -1.0f, 0.0f), 0.5736f, 162, 6 },
};

//! 灯りの光をさえぎる箱の表。灯りごとに、StageLight の m_occluderBoxStart から m_occluderBoxCount 個が並ぶ
static const OccluderBox OCCLUDER_BOXES[OCCLUDER_BOX_COUNT] = {
    // Wall_PerimPanel_576_24_c0（ExitSign_01 の光をさえぎる）
    { float3(-44.8f, 0.0f, 29.134f), float3(-44.4f, 4.0f, 34.3f) },
    // Wall_CulvertExit_01（ExitSign_01 の光をさえぎる）
    { float3(-44.4f, 0.0f, 29.9f), float3(-43.9f, 1.7f, 32.1f) },
    // Wall_PerimPanel_594_01_c0（ExitSign_01 の光をさえぎる）
    { float3(-44.3f, 0.0f, 34.4f), float3(-38.954f, 4.0f, 34.8f) },
    // Entry_Wicket_container（ExitSign_01 の光をさえぎる）
    { float3(-48.239f, 0.0f, 22.971f), float3(-45.801f, 2.592f, 29.029f) },
    // Entry_Wicket_wallN（ExitSign_01 の光をさえぎる）
    { float3(-44.8f, 0.0f, 26.55f), float3(-44.4f, 4.0f, 28.53f) },
    // Wall_PerimPanel_576_23_c1（ExitSign_01 の光をさえぎる）
    { float3(-44.9f, 0.0f, 28.533f), float3(-44.3f, 4.2f, 29.133f) },
    // Building_Roof_01（Flood_01 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallSouth_01_lintel0（Flood_01 の光をさえぎる）
    { float3(8.0f, 4.5f, 0.0f), float3(12.0f, 7.5f, 0.3f) },
    // Building_WallSouth_01_seg3（Flood_01 の光をさえぎる）
    { float3(12.0f, 0.0f, 0.0f), float3(35.0f, 7.5f, 0.3f) },
    // Building_WallSouth_01_seg1（Flood_01 の光をさえぎる）
    { float3(0.0f, 0.0f, 0.0f), float3(8.0f, 7.5f, 0.3f) },
    // Building_CeilingRooms_01（Flood_01 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Building_WallWest_01_seg3（Flood_01 の光をさえぎる）
    { float3(0.0f, 0.0f, 0.3f), float3(0.3f, 7.5f, 19.0f) },
    // Building_CeilingRooms_01（WallLamp_01 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Building_WallEast_01_seg1（WallLamp_01 の光をさえぎる）
    { float3(34.7f, 0.0f, 0.3f), float3(35.0f, 7.5f, 11.0f) },
    // Building_Roof_01（WallLamp_01 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_PartitionRoom_01_seg0（WallLamp_01 の光をさえぎる）
    { float3(26.0f, 0.0f, 7.9f), float3(34.7f, 4.6f, 8.1f) },
    // Building_WallSouth_01_seg3（WallLamp_01 の光をさえぎる）
    { float3(12.0f, 0.0f, 0.0f), float3(35.0f, 7.5f, 0.3f) },
    // Building_WallEast_01_seg3（WallLamp_01 の光をさえぎる）
    { float3(34.7f, 0.0f, 13.0f), float3(35.0f, 7.5f, 25.7f) },
    // Building_WallWest_01_seg1（WallLamp_02 の光をさえぎる）
    { float3(0.0f, 0.0f, 21.0f), float3(0.3f, 7.5f, 25.7f) },
    // Building_Roof_01（WallLamp_02 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallNorth_01_seg0（WallLamp_02 の光をさえぎる）
    { float3(0.0f, 0.0f, 25.7f), float3(35.0f, 7.5f, 26.0f) },
    // Building_WallWest_01_seg3（WallLamp_02 の光をさえぎる）
    { float3(0.0f, 0.0f, 0.3f), float3(0.3f, 7.5f, 19.0f) },
    // Building_WallWest_01_lintel0（WallLamp_02 の光をさえぎる）
    { float3(0.0f, 2.6f, 19.0f), float3(0.3f, 7.5f, 21.0f) },
    // Building_DoorLeaves_02_c0（WallLamp_02 の光をさえぎる）
    { float3(-0.08f, 0.0f, 21.0f), float3(0.0f, 2.4f, 22.0f) },
    // Building_Roof_01（Fluor_01 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallSouth_01_seg3（Fluor_01 の光をさえぎる）
    { float3(12.0f, 0.0f, 0.0f), float3(35.0f, 7.5f, 0.3f) },
    // Building_WallSouth_01_seg1（Fluor_01 の光をさえぎる）
    { float3(0.0f, 0.0f, 0.0f), float3(8.0f, 7.5f, 0.3f) },
    // Building_WallSouth_01_lintel0（Fluor_01 の光をさえぎる）
    { float3(8.0f, 4.5f, 0.0f), float3(12.0f, 7.5f, 0.3f) },
    // Shelf_PalletRack_0_05（Fluor_01 の光をさえぎる）
    { float3(11.4f, 0.0f, 6.0f), float3(12.5f, 4.0f, 8.7f) },
    // Shelf_PalletRack_2_03（Fluor_01 の光をさえぎる）
    { float3(7.5f, 0.0f, 6.0f), float3(8.6f, 4.0f, 8.7f) },
    // Building_Roof_01（Fluor_02 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallWest_01_seg3（Fluor_02 の光をさえぎる）
    { float3(0.0f, 0.0f, 0.3f), float3(0.3f, 7.5f, 19.0f) },
    // Shelf_PalletRack_0_03（Fluor_02 の光をさえぎる）
    { float3(6.4f, 0.0f, 11.4f), float3(7.5f, 4.0f, 14.1f) },
    // Shelf_PalletRack_2_01（Fluor_02 の光をさえぎる）
    { float3(2.45f, 0.0f, 11.4f), float3(3.55f, 4.0f, 14.1f) },
    // Shelf_PalletRack_2_02（Fluor_02 の光をさえぎる）
    { float3(6.4f, 0.0f, 8.7f), float3(7.5f, 4.0f, 11.4f) },
    // Shelf_PalletRack_1_01（Fluor_02 の光をさえぎる）
    { float3(2.45f, 0.0f, 8.7f), float3(3.55f, 4.0f, 11.4f) },
    // Building_Roof_01（Fluor_03 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_CeilingRooms_01（Fluor_03 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Shelf_PalletRack_0_07（Fluor_03 の光をさえぎる）
    { float3(12.5f, 0.0f, 11.4f), float3(13.6f, 4.0f, 14.1f) },
    // Shelf_PalletRack_1_08（Fluor_03 の光をさえぎる）
    { float3(16.4f, 0.0f, 11.4f), float3(17.5f, 4.0f, 14.1f) },
    // Shelf_PalletRack_0_08（Fluor_03 の光をさえぎる）
    { float3(16.4f, 0.0f, 8.7f), float3(17.5f, 4.0f, 11.4f) },
    // Shelf_PalletRack_2_06（Fluor_03 の光をさえぎる）
    { float3(12.5f, 0.0f, 8.7f), float3(13.6f, 4.0f, 11.4f) },
    // Building_Roof_01（Fluor_04 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallNorth_01_seg0（Fluor_04 の光をさえぎる）
    { float3(0.0f, 0.0f, 25.7f), float3(35.0f, 7.5f, 26.0f) },
    // Building_WallNorth_01_plinth1（Fluor_04 の光をさえぎる）
    { float3(0.0f, 0.0f, 26.0f), float3(35.0f, 1.0f, 26.1f) },
    // Shelf_PalletRack_0_06（Fluor_04 の光をさえぎる）
    { float3(11.4f, 0.0f, 14.1f), float3(12.5f, 4.0f, 16.8f) },
    // Shelf_PalletRack_1_07（Fluor_04 の光をさえぎる）
    { float3(12.5f, 0.0f, 14.1f), float3(13.6f, 4.0f, 16.8f) },
    // Shelf_PalletRack_2_04（Fluor_04 の光をさえぎる）
    { float3(7.5f, 0.0f, 14.1f), float3(8.6f, 4.0f, 16.8f) },
    // Building_Roof_01（Fluor_05 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_CeilingRooms_01（Fluor_05 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Building_WallNorth_01_seg0（Fluor_05 の光をさえぎる）
    { float3(0.0f, 0.0f, 25.7f), float3(35.0f, 7.5f, 26.0f) },
    // Building_Partition22_01_seg3（Fluor_05 の光をさえぎる）
    { float3(22.0f, 0.0f, 6.5f), float3(22.2f, 6.9f, 19.5f) },
    // Building_Partition22_01_seg4（Fluor_05 の光をさえぎる）
    { float3(22.0f, 0.0f, 22.0f), float3(22.2f, 6.9f, 25.7f) },
    // Building_WallNorth_01_plinth1（Fluor_05 の光をさえぎる）
    { float3(0.0f, 0.0f, 26.0f), float3(35.0f, 1.0f, 26.1f) },
    // Building_CeilingRooms_01（Panel_01 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Building_Roof_01（Panel_01 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_Partition22_01_seg3（Panel_01 の光をさえぎる）
    { float3(22.0f, 0.0f, 6.5f), float3(22.2f, 6.9f, 19.5f) },
    // Building_Partition26_01_seg4（Panel_01 の光をさえぎる）
    { float3(25.8f, 0.0f, 5.0f), float3(26.0f, 4.6f, 11.0f) },
    // Building_WallSouth_01_seg3（Panel_01 の光をさえぎる）
    { float3(12.0f, 0.0f, 0.0f), float3(35.0f, 7.5f, 0.3f) },
    // Building_PartitionRoom_01_seg0（Panel_01 の光をさえぎる）
    { float3(26.0f, 0.0f, 7.9f), float3(34.7f, 4.6f, 8.1f) },
    // Building_CeilingRooms_01（Panel_02 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Building_Roof_01（Panel_02 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_Partition22_01_seg3（Panel_02 の光をさえぎる）
    { float3(22.0f, 0.0f, 6.5f), float3(22.2f, 6.9f, 19.5f) },
    // Building_Partition26_01_seg5（Panel_02 の光をさえぎる）
    { float3(25.8f, 0.0f, 13.0f), float3(26.0f, 4.6f, 19.0f) },
    // Building_PartitionRoom_02_seg0（Panel_02 の光をさえぎる）
    { float3(26.0f, 0.0f, 15.9f), float3(34.7f, 4.6f, 16.1f) },
    // Building_Partition26_01_seg4（Panel_02 の光をさえぎる）
    { float3(25.8f, 0.0f, 5.0f), float3(26.0f, 4.6f, 11.0f) },
    // Building_CeilingRooms_01（Panel_03 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Building_Roof_01（Panel_03 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallNorth_01_seg0（Panel_03 の光をさえぎる）
    { float3(0.0f, 0.0f, 25.7f), float3(35.0f, 7.5f, 26.0f) },
    // Building_Partition22_01_seg3（Panel_03 の光をさえぎる）
    { float3(22.0f, 0.0f, 6.5f), float3(22.2f, 6.9f, 19.5f) },
    // Building_Partition22_01_seg4（Panel_03 の光をさえぎる）
    { float3(22.0f, 0.0f, 22.0f), float3(22.2f, 6.9f, 25.7f) },
    // Building_Partition26_01_seg6（Panel_03 の光をさえぎる）
    { float3(25.8f, 0.0f, 21.0f), float3(26.0f, 4.6f, 25.7f) },
    // Building_CeilingRooms_01（Panel_04 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Building_Roof_01（Panel_04 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallSouth_01_seg3（Panel_04 の光をさえぎる）
    { float3(12.0f, 0.0f, 0.0f), float3(35.0f, 7.5f, 0.3f) },
    // Building_WallEast_01_seg1（Panel_04 の光をさえぎる）
    { float3(34.7f, 0.0f, 0.3f), float3(35.0f, 7.5f, 11.0f) },
    // Building_PartitionRoom_01_seg0（Panel_04 の光をさえぎる）
    { float3(26.0f, 0.0f, 7.9f), float3(34.7f, 4.6f, 8.1f) },
    // Building_Partition26_01_seg4（Panel_04 の光をさえぎる）
    { float3(25.8f, 0.0f, 5.0f), float3(26.0f, 4.6f, 11.0f) },
    // Building_CeilingRooms_01（Panel_05 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Building_Roof_01（Panel_05 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallEast_01_seg3（Panel_05 の光をさえぎる）
    { float3(34.7f, 0.0f, 13.0f), float3(35.0f, 7.5f, 25.7f) },
    // Building_WallEast_01_seg1（Panel_05 の光をさえぎる）
    { float3(34.7f, 0.0f, 0.3f), float3(35.0f, 7.5f, 11.0f) },
    // Building_PartitionRoom_01_seg0（Panel_05 の光をさえぎる）
    { float3(26.0f, 0.0f, 7.9f), float3(34.7f, 4.6f, 8.1f) },
    // Building_PartitionRoom_02_seg0（Panel_05 の光をさえぎる）
    { float3(26.0f, 0.0f, 15.9f), float3(34.7f, 4.6f, 16.1f) },
    // Building_CeilingRooms_01（Server_01 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Building_Roof_01（Server_01 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallNorth_01_seg0（Server_01 の光をさえぎる）
    { float3(0.0f, 0.0f, 25.7f), float3(35.0f, 7.5f, 26.0f) },
    // Building_Partition26_01_seg6（Server_01 の光をさえぎる）
    { float3(25.8f, 0.0f, 21.0f), float3(26.0f, 4.6f, 25.7f) },
    // Building_Partition26_01_seg5（Server_01 の光をさえぎる）
    { float3(25.8f, 0.0f, 13.0f), float3(26.0f, 4.6f, 19.0f) },
    // Building_WallNorth_01_plinth1（Server_01 の光をさえぎる）
    { float3(0.0f, 0.0f, 26.0f), float3(35.0f, 1.0f, 26.1f) },
    // Building_CeilingRooms_01（Server_02 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Building_Roof_01（Server_02 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallEast_01_seg3（Server_02 の光をさえぎる）
    { float3(34.7f, 0.0f, 13.0f), float3(35.0f, 7.5f, 25.7f) },
    // Building_PartitionRoom_02_seg0（Server_02 の光をさえぎる）
    { float3(26.0f, 0.0f, 15.9f), float3(34.7f, 4.6f, 16.1f) },
    // Building_WallEast_01_plinth4（Server_02 の光をさえぎる）
    { float3(35.0f, 0.0f, 13.0f), float3(35.1f, 1.0f, 25.7f) },
    // Server_ServerRack_0_04（Server_02 の光をさえぎる）
    { float3(32.0f, 0.0f, 19.8f), float3(32.8f, 2.2f, 21.0f) },
    // Container_Container_Tan_03（Sodium_01 の光をさえぎる）
    { float3(-24.029f, 2.591f, -18.719f), float3(-17.971f, 5.183f, -16.281f) },
    // Light_SodiumPole_01（Sodium_01 の光をさえぎる）
    { float3(-24.88f, 0.0f, -21.48f), float3(-24.32f, 6.0f, -20.92f) },
    // Container_Container_Blue_04（Sodium_01 の光をさえぎる）
    { float3(-24.029f, 0.0f, -18.719f), float3(-17.971f, 2.592f, -16.281f) },
    // Container_Container_Tan_02（Sodium_01 の光をさえぎる）
    { float3(-34.029f, 0.0f, -20.219f), float3(-27.971f, 2.592f, -17.781f) },
    // Container_Container_Red_03（Sodium_01 の光をさえぎる）
    { float3(-34.029f, 0.0f, -17.779f), float3(-27.971f, 2.592f, -15.341f) },
    // Container_Container_Green_02（Sodium_01 の光をさえぎる）
    { float3(-20.719f, 0.0f, -29.529f), float3(-18.281f, 2.592f, -23.471f) },
    // Light_SodiumPole_02（Sodium_02 の光をさえぎる）
    { float3(-33.28f, 0.0f, -9.28f), float3(-32.72f, 6.0f, -8.72f) },
    // Container_Container_Blue_05（Sodium_02 の光をさえぎる）
    { float3(-30.719f, 2.591f, -7.529f), float3(-28.281f, 5.183f, -1.471f) },
    // Container_Container_Green_04（Sodium_02 の光をさえぎる）
    { float3(-39.029f, 0.0f, -7.219f), float3(-32.971f, 2.592f, -4.781f) },
    // Container_Container_Tan_04（Sodium_02 の光をさえぎる）
    { float3(-30.719f, 0.0f, -7.529f), float3(-28.281f, 2.592f, -1.471f) },
    // Container_Container_Red_03（Sodium_02 の光をさえぎる）
    { float3(-34.029f, 0.0f, -17.779f), float3(-27.971f, 2.592f, -15.341f) },
    // Container_Container_Red_02（Sodium_02 の光をさえぎる）
    { float3(-40.719f, 2.591f, -20.529f), float3(-38.281f, 5.183f, -14.471f) },
    // Light_SodiumPole_03（Sodium_03 の光をさえぎる）
    { float3(-13.78f, 0.0f, -9.28f), float3(-13.22f, 6.0f, -8.72f) },
    // Container_Container_Red_05（Sodium_03 の光をさえぎる）
    { float3(-18.529f, 0.0f, -7.719f), float3(-12.471f, 2.592f, -5.281f) },
    // Container_Container_Red_04（Sodium_03 の光をさえぎる）
    { float3(-12.219f, 0.0f, -21.029f), float3(-9.781f, 2.592f, -14.971f) },
    // Container_Container_Green_05（Sodium_03 の光をさえぎる）
    { float3(-18.529f, 0.0f, -5.279f), float3(-12.471f, 2.592f, -2.841f) },
    // Container_Container_Tan_03（Sodium_03 の光をさえぎる）
    { float3(-24.029f, 2.591f, -18.719f), float3(-17.971f, 5.183f, -16.281f) },
    // Container_Container_Blue_06（Sodium_03 の光をさえぎる）
    { float3(-10.219f, 0.0f, -4.529f), float3(-7.781f, 2.592f, 1.529f) },
    // Building_GuardBooth_01（WallLamp_03 の光をさえぎる）
    { float3(34.9f, 0.0f, -30.4f), float3(38.1f, 2.8f, -27.6f) },
    // Wall_PerimPanel_485_01_c0（WallLamp_03 の光をさえぎる）
    { float3(35.2f, 0.0f, -34.8f), float3(39.45f, 4.0f, -34.4f) },
    // Wall_PerimPanel_485_02_c0（WallLamp_03 の光をさえぎる）
    { float3(40.05f, 0.0f, -34.8f), float3(44.3f, 4.0f, -34.4f) },
    // Gate_MainGate_01_c1（WallLamp_03 の光をさえぎる）
    { float3(34.0f, 0.0f, -35.05f), float3(34.9f, 4.6f, -34.15f) },
    // Wall_PerimPanel_485_01_c1（WallLamp_03 の光をさえぎる）
    { float3(34.6f, 0.0f, -34.9f), float3(35.2f, 4.2f, -34.3f) },
    // Wall_PerimPanel_485_02_c1（WallLamp_03 の光をさえぎる）
    { float3(39.45f, 0.0f, -34.9f), float3(40.05f, 4.2f, -34.3f) },
    // Entry_Loading_trailer（Flood_02 の光をさえぎる）
    { float3(-6.0f, 0.0f, -38.5f), float3(2.0f, 3.9f, -36.0f) },
    // Wall_PerimPanel_580_09_c0（Flood_02 の光をさえぎる）
    { float3(2.167f, 0.0f, -34.8f), float3(7.375f, 4.0f, -34.4f) },
    // Vehicle_BoxTruck_01_body（Flood_02 の光をさえぎる）
    { float3(4.975f, 0.0f, -28.3f), float3(12.475f, 3.94f, -25.7f) },
    // Entry_Loading_wallE（Flood_02 の光をさえぎる）
    { float3(-1.5f, 0.0f, -34.8f), float3(1.564f, 4.0f, -34.4f) },
    // Wall_PerimPanel_580_07_c0（Flood_02 の光をさえぎる）
    { float3(-9.45f, 0.0f, -34.8f), float3(-4.242f, 4.0f, -34.4f) },
    // Wall_PerimPanel_580_10_c0（Flood_02 の光をさえぎる）
    { float3(7.975f, 0.0f, -34.8f), float3(13.183f, 4.0f, -34.4f) },
    // Wall_PerimPanel_576_01_c0（Flood_03 の光をさえぎる）
    { float3(44.4f, 0.0f, -34.3f), float3(44.8f, 4.0f, -29.134f) },
    // Wall_PerimPanel_485_02_c0（Flood_03 の光をさえぎる）
    { float3(40.05f, 0.0f, -34.8f), float3(44.3f, 4.0f, -34.4f) },
    // Wall_PerimPanel_576_02_c0（Flood_03 の光をさえぎる）
    { float3(44.4f, 0.0f, -28.533f), float3(44.8f, 4.0f, -23.367f) },
    // Wall_PerimPanel_485_01_c0（Flood_03 の光をさえぎる）
    { float3(35.2f, 0.0f, -34.8f), float3(39.45f, 4.0f, -34.4f) },
    // Wall_PerimPanel_576_03_c0（Flood_03 の光をさえぎる）
    { float3(44.4f, 0.0f, -22.766f), float3(44.8f, 4.0f, -17.6f) },
    // Building_GuardBooth_01（Flood_03 の光をさえぎる）
    { float3(34.9f, 0.0f, -30.4f), float3(38.1f, 2.8f, -27.6f) },
    // Building_Roof_01（Flood_04 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_CeilingRooms_01（Flood_04 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Building_WallSouth_01_seg3（Flood_04 の光をさえぎる）
    { float3(12.0f, 0.0f, 0.0f), float3(35.0f, 7.5f, 0.3f) },
    // Building_WallEast_01_seg1（Flood_04 の光をさえぎる）
    { float3(34.7f, 0.0f, 0.3f), float3(35.0f, 7.5f, 11.0f) },
    // Building_Partition22_01_seg3（Flood_04 の光をさえぎる）
    { float3(22.0f, 0.0f, 6.5f), float3(22.2f, 6.9f, 19.5f) },
    // Building_WallEast_01_seg3（Flood_04 の光をさえぎる）
    { float3(34.7f, 0.0f, 13.0f), float3(35.0f, 7.5f, 25.7f) },
    // Building_Roof_01（Sodium_04 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallNorth_01_seg0（Sodium_04 の光をさえぎる）
    { float3(0.0f, 0.0f, 25.7f), float3(35.0f, 7.5f, 26.0f) },
    // Pipe_PipeRack_60_02_pipes（Sodium_04 の光をさえぎる）
    { float3(5.0f, 4.6f, 31.05f), float3(11.0f, 5.5f, 33.55f) },
    // Light_SodiumPole_04（Sodium_04 の光をさえぎる）
    { float3(7.72f, 0.0f, 30.12f), float3(8.28f, 6.0f, 30.68f) },
    // Building_CeilingRooms_01（Sodium_04 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Pipe_PipeRack_60_01_pipes（Sodium_04 の光をさえぎる）
    { float3(-1.0f, 4.6f, 31.05f), float3(5.0f, 5.5f, 33.55f) },
    // Building_Roof_01（Sodium_05 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallNorth_01_seg0（Sodium_05 の光をさえぎる）
    { float3(0.0f, 0.0f, 25.7f), float3(35.0f, 7.5f, 26.0f) },
    // Building_CeilingRooms_01（Sodium_05 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Pipe_PipeRack_60_06_pipes（Sodium_05 の光をさえぎる）
    { float3(29.0f, 4.6f, 31.05f), float3(35.0f, 5.5f, 33.55f) },
    // Building_WallEast_01_seg3（Sodium_05 の光をさえぎる）
    { float3(34.7f, 0.0f, 13.0f), float3(35.0f, 7.5f, 25.7f) },
    // Pipe_PipeRack_60_05_pipes（Sodium_05 の光をさえぎる）
    { float3(23.0f, 4.6f, 31.05f), float3(29.0f, 5.5f, 33.55f) },
    // Building_Roof_01（Searchlight_01 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Building_WallNorth_01_seg0（Searchlight_01 の光をさえぎる）
    { float3(0.0f, 0.0f, 25.7f), float3(35.0f, 7.5f, 26.0f) },
    // Building_WallWest_01_seg3（Searchlight_01 の光をさえぎる）
    { float3(0.0f, 0.0f, 0.3f), float3(0.3f, 7.5f, 19.0f) },
    // Building_WallWest_01_seg1（Searchlight_01 の光をさえぎる）
    { float3(0.0f, 0.0f, 21.0f), float3(0.3f, 7.5f, 25.7f) },
    // Machine_GenShed_01（Searchlight_01 の光をさえぎる）
    { float3(-18.2f, 0.0f, 25.5f), float3(-11.8f, 3.1f, 28.5f) },
    // Building_CeilingRooms_01（Searchlight_01 の光をさえぎる）
    { float3(22.2f, 4.6f, 0.3f), float3(34.7f, 6.9f, 25.7f) },
    // Light_SodiumPole_06（Sodium_06 の光をさえぎる）
    { float3(-22.78f, 0.0f, 12.22f), float3(-22.22f, 6.0f, 12.78f) },
    // Tank_FuelTank_02（Sodium_06 の光をさえぎる）
    { float3(-35.125f, 0.0f, 17.7f), float3(-24.875f, 3.5f, 21.3f) },
    // Machine_GenShed_02（Sodium_06 の光をさえぎる）
    { float3(-18.2f, 0.0f, 16.5f), float3(-11.8f, 3.1f, 19.5f) },
    // Pipe_PipeRack_50_02_pipes（Sodium_06 の光をさえぎる）
    { float3(-24.0f, 4.6f, 6.75f), float3(-19.0f, 5.5f, 9.25f) },
    // Pipe_PipeRack_50_01_pipes（Sodium_06 の光をさえぎる）
    { float3(-29.0f, 4.6f, 6.75f), float3(-24.0f, 5.5f, 9.25f) },
    // Tank_FuelTank_01（Sodium_06 の光をさえぎる）
    { float3(-35.125f, 0.0f, 23.2f), float3(-24.875f, 3.5f, 26.8f) },
    // Building_Roof_01（Sodium_07 の光をさえぎる）
    { float3(0.3f, 6.9f, 0.3f), float3(34.7f, 7.2f, 25.7f) },
    // Light_SodiumPole_07（Sodium_07 の光をさえぎる）
    { float3(-9.28f, 0.0f, 22.22f), float3(-8.72f, 6.0f, 22.78f) },
    // Building_WallNorth_01_seg0（Sodium_07 の光をさえぎる）
    { float3(0.0f, 0.0f, 25.7f), float3(35.0f, 7.5f, 26.0f) },
    // Building_WallWest_01_seg3（Sodium_07 の光をさえぎる）
    { float3(0.0f, 0.0f, 0.3f), float3(0.3f, 7.5f, 19.0f) },
    // Machine_GenShed_01（Sodium_07 の光をさえぎる）
    { float3(-18.2f, 0.0f, 25.5f), float3(-11.8f, 3.1f, 28.5f) },
    // Machine_GenShed_02（Sodium_07 の光をさえぎる）
    { float3(-18.2f, 0.0f, 16.5f), float3(-11.8f, 3.1f, 19.5f) },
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

    // 透明な所を描くと、奥行きだけが書き込まれ、あとから描く奥の建物や地面が隠れて夜空が見えるため、捨てる
    clip(baseColor.a - ALPHA_CUTOFF);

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
    // 露出・トーンマップ・sRGB への変換は、PostProcess の最後に画面全体で1回だけ行う
    //--------------------------------------------------------------
    // 自己発光色は光が当たらない面でも見える輝度のため、光源ごとの計算とは別に足す
    // 看板や画面は、面全体ではなく文字や模様の形だけが光るように、テクスチャを掛ける
    float3 emission = m_material.m_emission.rgb;
    if(m_isEmissiveTextureUsed != 0) {
        emission *= ConvertSrgbToLinear(emissiveTexture.Sample(anisotropicWrapSampler, input.m_texcoord).rgb);
    }
    radiance += emission;

    // 自動露出・ブルームが明るさの範囲の広い値を読むため、ここではリニアの輝度のまま書き出す
    // m_exposureEv は、自動露出の上に掛ける手動の補正として残す
    const float3 exposedRadiance = radiance * exp2(m_exposureEv);

    // 背景の夜空と同じリニアの輝度へ近づけて、遠くの形を夜空に溶かす
    const float fogAmount = saturate((viewDistance - FOG_START_DISTANCE) / (FOG_END_DISTANCE - FOG_START_DISTANCE)) * FOG_MAX_AMOUNT;

    return float4(lerp(exposedRadiance, FOG_COLOR, fogAmount), baseColor.a);
}
