//----------------------------------------------------------------------------
//! @file  postMilkyWayCS.hlsl
//! @brief 天の川の全天の地図を、起動時に一度だけ焼き付けるコンピュートシェーダー
//----------------------------------------------------------------------------
// 地図の 1 テクセルは、銀河経度・銀河緯度の 1 方向。postCompositePS.hlsl が、夜空の向きをこの地図で読む
// 天の川の形の計算は、授業（ゲームグラフィックス）の PrecomputedAtmosphericScattering の
// shaders/ps_milky_way.fx から、1 文字も変えずに写した。変えたのは、画面を覆う四角形のピクセルシェーダーで
// 焼き付けていた所を、コンピュートシェーダーでテクセルごとに書く形にした所だけ
// 出力の RGB は平滑な夜空の背景を 1 としたときの色の倍率、A は塵の透過率

//============================================================================
//! @name 定数
//============================================================================
//!@{

//! π は float 精度で保存される。桁数の多い部分は丸められる
static const float PI                 = 3.14159265358979323846f;
static const float DEGREES_TO_RADIANS = PI / 180.0f;

//! 銀河面が夜空に加える光のスケール。モデルの光の形は最大強度のまま保たれ、その形が背景の何倍の
//! 明るさになるかはこの定数だけで定義される。実測で最も明るい星雲の塊は背景の暗い恒星光の約 8 倍
//! （いて座で 1500 microcd/m²、米国立公園局の自然参照値）。全天平均は 250 microcd/m²
static const float BAND_SCALE = 0.40f;

//!@}

//----------------------------------------------------------------------------
//! セル番号の組から整数のハッシュをつくり、32 ビット全域へ値を広げる
//! @param  [in] longitudeCell 経度方向のセル番号
//! @param  [in] latitudeCell  緯度方向のセル番号
//! @return 入力両方の全ビットに依存する整数値
//! @detail 乗算、XOR、論理シフトだけを繰り返すビット混合です。sin で作るものと違い、どの
//!         GPU でも同じ値になります。ばらつきも均等になります。
//----------------------------------------------------------------------------
static uint MixBits(uint longitudeCell, uint latitudeCell)
{
    uint hash = longitudeCell * 0x9E3779B1u ^ latitudeCell * 0x85EBCA77u;    // 経度・緯度で異なる定数倍を掛けることで、2 つの寄与の桁の重なりを避ける

    // 掛け算と右シフトを交互に繰り返して、どの桁も他の桁へ伝播させる
    hash ^= hash >> 16;
    hash *= 0x7FEB352Du;
    hash ^= hash >> 15;
    hash *= 0x846CA68Bu;
    hash ^= hash >> 16;
    return hash;
}

//----------------------------------------------------------------------------
//! ハッシュの整数値を 0〜1 の実数へ正規化する
//! @param  [in] longitudeCell 経度方向のセル番号
//! @param  [in] latitudeCell  緯度方向のセル番号
//! @return 0〜1 の疑似乱数
//! @detail 32 ビット整数を 2 の 32 乗で割って正規化します。上限の 1 は出ません。
//----------------------------------------------------------------------------
static float Hash01(int longitudeCell, int latitudeCell)
{
    return (float)MixBits((uint)longitudeCell, (uint)latitudeCell) * (1.0f / 4294967296.0f);
}

//----------------------------------------------------------------------------
//! 格子の頂点に置いた疑似乱数を、5 次多項式の重みで双線形に補間してつなぐバリューノイズ
//! @param  [in] longitude      銀河経度（-180〜180 度）
//! @param  [in] latitude       銀河緯度（-90〜90 度）
//! @param  [in] cellsLongitude 経度方向のセル数
//! @param  [in] cellsLatitude  緯度方向のセル数
//! @return 0〜1 のノイズ値
//! @detail 銀河経度 -180 度と銀河緯度 -90 度を原点とする格子で読み取ります。経度軸はセル番号へ
//!         変換する前に 1 周の範囲へ折り返すので、周のどちら側のセルも同じ値になり、継ぎ目に
//!         段が出ません。重みは 5 次多項式で、セルの境界で 2 階微分まで連続します。3 次だと
//!         セルの継ぎ目に筋が出て、雲の帯が継ぎ接ぎに見えます。
//----------------------------------------------------------------------------
static float ValueNoise(float longitude, float latitude, int cellsLongitude, int cellsLatitude)
{
    // 経度軸の 1 周は cellsLongitude セルぶん。塵の場は読む前に歪曲がかかり、1 周の範囲から
    // 1 周未満だけ外へ出るため、片側に 1 セルぶん折り返せば必ず周の元の位置へ戻る
    float gridX = (longitude + 180.0f) / 360.0f * (float)cellsLongitude;

    if(gridX < 0.0f) {
        gridX += (float)cellsLongitude;
    }
    if(gridX >= (float)cellsLongitude) {
        gridX -= (float)cellsLongitude;
    }

    const float gridY = (latitude + 90.0f) / 180.0f * (float)cellsLatitude;

    const int   cellX     = (int)floor(gridX);
    const int   cellY     = (int)floor(gridY);
    const float fractionX = gridX - (float)cellX;
    const float fractionY = gridY - (float)cellY;

    // 5 次多項式の補間重み。2 階微分まで連続
    const float weightX = fractionX * fractionX * fractionX * (fractionX * (fractionX * 6.0f - 15.0f) + 10.0f);
    const float weightY = fractionY * fractionY * fractionY * (fractionY * (fractionY * 6.0f - 15.0f) + 10.0f);

    // 4 つの角のセル番号。経度は最後のセルの次の番号を先頭へ戻して周の継ぎ目をなくす
    const int left  = cellX;
    const int right = cellX + 1 == cellsLongitude ? 0 : cellX + 1;
    const int lower = cellY;
    const int upper = cellY + 1;

    return lerp(lerp(Hash01(left, lower), Hash01(right, lower), weightX), lerp(Hash01(left, upper), Hash01(right, upper), weightX), weightY);
}

//----------------------------------------------------------------------------
//! 周波数を 2 倍ずつ上げ、振幅を falloff ずつ減らして重ねる多重オクターブノイズ
//! @param  [in] longitude     銀河経度（-180〜180 度）
//! @param  [in] latitude      銀河緯度（-90〜90 度）
//! @param  [in] cellsLatitude 最も細かいオクターブの緯度方向セル数
//! @param  [in] octaves       オクターブ数
//! @param  [in] stretch       粗いオクターブの銀河面に沿った引き伸ばし倍率
//! @param  [in] falloff       オクターブ 1 つごとの振幅の減衰比
//! @return 平均が 0.5 になるよう正規化した 0〜1 のノイズ値
//! @detail 粗いオクターブは銀河面に沿って引き伸ばされるので、帯に沿った筋になります。細かい
//!         オクターブは丸い斑のままになります。
//!         帯の粒立ちは falloff が浅いほど細かくなります。通常の減衰比では細かいオクターブの強さが残らず
//!         帯がぼやけます。帯の光は有限個の分解できない星の総和なので、小さい領域ほど
//!         数える星が減ってゆらぎの割合が大きくなります。実測の帯が粒状に見えるのはこの
//!         ためで、ここでの falloff はそれに合わせて通常より浅くし、最も細かい構造まで粒が
//!         残るようにしています。
//----------------------------------------------------------------------------
static float BandNoise(float longitude, float latitude, int cellsLatitude, int octaves, float stretch, float falloff)
{
    float total     = 0.0f;    // 振幅で重み付けしたノイズの総和。この重み付けがそのまま振幅の比になる
    float amplitude = 1.0f;
    float weight    = 0.0f;    // 振幅の総和。平均 0.5 へ正規化する割る数

    for(int octave = 0; octave < octaves; ++octave) {
        // 引き伸ばしたオクターブの構造は銀河面に沿うので、周のセル幅が緯度方向のセル幅と
        // 同じになるまで経度方向のセル数を減らす
        const int cellsLongitude = max(1, (int)((float)cellsLatitude / stretch + 0.5f));

        total  += amplitude * ValueNoise(longitude, latitude, cellsLongitude, cellsLatitude);
        weight += amplitude;

        amplitude     *= falloff;                      // 次のオクターブの振幅へ
        cellsLatitude *= 2;                            // オクターブの周波数が 1 段ごとに 2 倍になるため
        stretch        = max(1.0f, stretch * 0.5f);    // 細かいオクターブは引き伸ばしを弱め、下限は 1
    }

    return total / weight;
}

//----------------------------------------------------------------------------
//! 銀河面からの高さに対する、帯の明るさのプロファイル
//! @param  [in] height 歪んだ銀河面からの高さ（度）
//! @param  [in] scale  帯の半幅スケール（度）
//! @return 高さ 0 で 1、離れるほど 0 へ減る係数
//! @detail 円盤を縁から見たときの、高さに対する明るさのプロファイルは sech の 2 乗になります。
//!         cosh は高さで値が発散するため、指数だけで書き直して計算します。
//----------------------------------------------------------------------------
static float BandProfile(float height, float scale)
{
    const float decay = exp(-abs(height) / scale);    // sech の定義のうち、高さに応じた指数の減衰部

    return 4.0f * decay * decay / ((1.0f + decay * decay) * (1.0f + decay * decay));
}

//--------------------------------------------------------------
//! 銀河座標の 1 方向について、積分恒星光の色と塵の透過率をまとめた構造体
//! @detail 色も塵の透過率も、銀河座標の方向だけで計算される量です。
//--------------------------------------------------------------
struct NightSkySample {
    float3 tint_;    //!< 色。平滑な夜空の背景を 1 としたときの倍率
    float  dust_;    //!< 背後の光の塵の透過率。塵がない所は 1
};

//--------------------------------------------------------------
//! 目に見える名前の付いた雲と星団 1 つを記述する構造体
//! @detail 明るい雲も暗い雲も、銀河面に沿って傾いた楕円のガウス分布で表します。
//--------------------------------------------------------------
struct MilkyWayFeature {
    float longitude_;    //!< 銀河経度の中心（度）
    float latitude_;     //!< 銀河緯度の中心。銀河面からの高さ（度）
    float width_;        //!< 銀河面に沿った広がり（度）
    float height_;       //!< 銀河面に直角な広がり（度）
    float tilt_;         //!< 銀河面に対する楕円の傾き（度）
    float strength_;     //!< 光の加減。正なら明るい雲、負なら暗い雲の量
};

//----------------------------------------------------------------------------
//! 名前の付いた雲 1 つの 1 方向での重み。雲の中心で 1 で、ガウス分布で減る
//! @param  [in] longitude 銀河経度（-180〜180 度）
//! @param  [in] latitude  銀河緯度（-90〜90 度）
//! @param  [in] feature   調べる名前の付いた雲
//! @return 0〜1 のガウス重み
//! @detail 暗い雲はガウスの裾を、雲自身のスケールのノイズで乱し、モデルの楕円分布の境界ではなく
//!         裂けたような形にします。
//----------------------------------------------------------------------------
static float FeatureWeight(float longitude, float latitude, const MilkyWayFeature feature)
{
    // 周のどちら側から測っても 1 つの雲として続くように、経度の隔たりは短い方から測る
    float separationLongitude = longitude - feature.longitude_ + 180.0f;

    separationLongitude -= floor(separationLongitude / 360.0f) * 360.0f;
    separationLongitude -= 180.0f;

    const float separationLatitude = latitude - feature.latitude_;    // 緯度方向の雲の中心からの隔たり（度）
    const float tilt               = feature.tilt_ * DEGREES_TO_RADIANS;

    const float along  = separationLongitude * cos(tilt) + separationLatitude * sin(tilt);     // 楕円の長軸方向の隔たり（度）
    const float across = -separationLongitude * sin(tilt) + separationLatitude * cos(tilt);    // 楕円の短軸方向の隔たり（度）

    const float alongSquared  = along * along / (feature.width_ * feature.width_);        // 長軸方向の隔たりの正規化した 2 乗
    const float acrossSquared = across * across / (feature.height_ * feature.height_);    // 短軸方向の隔たりの正規化した 2 乗
    const float gaussian      = exp(-(alongSquared + acrossSquared));                     // 加工前のガウス重み

    if(feature.strength_ >= 0.0f) {
        return gaussian;
    }

    // 雲自身のスケールのノイズを、ガウスにかける指数に使う。ノイズが 0.5 を超えると雲は
    // 広がり、1 を超えるあたりまで下がると雲は引き締まる
    const int   cellsLatitude = max(8, (int)(90.0f / feature.height_ + 0.5f));    // 緯度方向のセル幅が雲の短軸の広がりになるための数
    const float wobble        = ValueNoise(longitude, latitude, max(2, cellsLatitude / 4), cellsLatitude);
    const float squeeze       = 0.45f + 1.1f * wobble;    // ガウスの減衰の傾きを整える係数

    return pow(gaussian, squeeze);
}

//============================================================================
//! @name 名前の付いた雲と星団
//============================================================================
//!@{

//! 目視の天の川で名前が付いている雲と星団。strength_ は明るい雲が正、暗い雲が負
static const MilkyWayFeature MILKY_WAY_FEATURES[16] = {
    {  5.5f,   3.0f,  7.0f, 2.5f, -8.0f, -0.55f}, // パイ星雲（Pipe）。帯の中に横たわる暗雲
    {354.0f,  -1.0f, 12.0f, 3.5f,  5.0f, -0.45f}, // へび座から狼座までの塵
    {170.5f, -13.5f,  6.5f, 4.5f,  0.0f, -0.40f}, // おうし座の暗星雲。銀河面から外れる
    {353.5f,  17.5f,  5.0f, 4.0f, 15.0f, -0.35f}, // さそり座ρ星の複合暗雲
    { 86.0f,   0.5f, 20.0f, 4.0f, 12.0f, -0.45f}, // はくちょう座まで続く裂け目の続き
    {  4.5f,  -2.5f,  2.5f, 2.0f,  0.0f,  0.90f}, // M24。小いて座の星雲
    {  6.8f,  -1.3f,  1.2f, 0.9f,  0.0f,  0.50f}, // M8。潟湖（Lagoon）星雲
    {  6.3f,  -2.0f,  1.0f, 0.8f,  0.0f,  0.40f}, // M20。三裂（Trifid）星雲
    { 16.9f,   0.8f,  1.5f, 1.1f,  0.0f,  0.45f}, // M16。鷲（Eagle）星雲
    { 15.1f,  -0.7f,  1.3f, 1.0f,  0.0f,  0.45f}, // M17。Ω星雲
    { 28.0f,  -1.5f,  7.0f, 3.5f,  0.0f,  0.60f}, // 楯座（Scutum）の星雲
    {335.0f,  -1.5f, 11.0f, 3.5f,  0.0f,  0.45f}, // ノルマ（Norma）腕が帯を持ち上げる
    { 84.0f,   2.0f,  9.0f, 4.5f, 10.0f,  0.60f}, // はくちょう座γ星のまわりの星雲
    {166.6f, -23.7f,  2.0f, 2.0f,  0.0f,  0.35f}, // M45。昴（Pleiades）
    {146.5f,  -4.5f,  3.0f, 3.0f,  0.0f,  0.30f}, // ペルセウス座の二重星団
    {209.0f, -19.0f,  2.5f, 2.0f,  0.0f,  0.30f}, // M42。オリオン大星雲の領域
};

//!@}

//----------------------------------------------------------------------------
//! この銀河の 1 方向での積分恒星光の色と塵の透過率を、平滑な夜空の背景の倍率で返す
//! @param  [in] longitude 銀河経度（-180〜180 度）
//! @param  [in] latitude  銀河緯度（-90〜90 度）
//! @return 色と塵の透過率を NightSkySample に詰めた値
//! @detail 光は内側から見た円盤が占めます。銀河面に沿って積み上がり、いて座の中心へ向かって
//!         最も明るくなり、グレートリフトと石炭袋の塵に断ち切られます。帯は一様な光では
//!         ありません。分解できない星の雲の塊は互いの中にもっと細かい塊を内側に持ち、
//!         銀河面に沿って流れた塵の霞はその中にある、という構造になっています。目に見える
//!         名前の付いた雲と星団はその上に置かれています。
//!
//!         色は光の成分そのものです。若い円盤は青白く、古いバルジは暖かく、塵の層を抜けて
//!         届く光は、塵が青い光を吸収して減らすので赤く色が変わります。
//----------------------------------------------------------------------------
static NightSkySample ComputeNightSky(float longitude, float latitude)
{
    //---- 銀河面は空を直線に渡らない ----
    // 外側の円盤は歪んでいて、ある方向へ持ち上がり、別の方角へ 2 度ほど沈む。帯を形作るすべては
    // 天球の赤道ではなく、その歪んだ真の面からの高さで測る
    const float longitudeRadians = longitude * DEGREES_TO_RADIANS;
    const float warp             = 2.6f * sin(longitudeRadians) + 0.8f * sin(2.0f * longitudeRadians);    // 銀河面の歪み（度）
    const float height           = latitude - warp;                                                       // 歪んだ銀河面からの高さ（度）

    //---- 視線が円盤の中をどれだけ深く進むか ----
    // いて座へ向かうと視線は混み合った銀河中心に届き、はくちょう座へ向かうと細い外側の円盤を
    // 走り出て、そこは何倍も暗い
    const float towardsCentre = cos(longitudeRadians);                                                              // 銀河中心方向の成分
    const float outward       = 0.5f * (1.0f - towardsCentre);                                                      // 外側の円盤へ向かう割合
    const float centreWeight  = 0.76f + 0.30f * towardsCentre + 0.70f * exp(-(longitude * longitude) / 1600.0f);    // 銀河中心の混み合う星の重み

    //---- 星と星の間の塵の霞 ----
    // 帯に沿って流れ、銀河中心で最も濃くなる。読む場をまず歪曲にかけ、筋が平行に並ぶのではなく
    // 交差して枝分かれする筋にする。その後、経度方向のセルを緯度方向より広い格子で読み出すと、
    // すべての筋が銀河面に沿って伸びる
    const float warpLongitude = ValueNoise(longitude, height, 8, 32) - 0.5f;                    // 塵の場を歪む経度方向のずらし
    const float warpLatitude  = ValueNoise(longitude + 91.0f, height - 37.0f, 8, 32) - 0.5f;    // 塵の場を歪む緯度方向のずらし
    const float dustLongitude = longitude + 16.0f * warpLongitude;                              // 歪んだ経度座標
    const float dustLatitude  = height + 7.0f * warpLatitude;                                   // 歪んだ緯度座標

    const float haze       = BandNoise(dustLongitude, dustLatitude, 48, 5, 8.0f, 0.8f);                       // 塵の霞の密度場（0〜1）
    const float hazeColumn = 0.80f * BandProfile(height, 3.4f) * (0.40f + 0.60f * saturate(centreWeight));    // 霞の柱の強さ

    float opticalDepth = hazeColumn * pow(saturate(haze), 1.2f);    // 光学的深度。銀河面の塵と霞の総量

    //---- 名前の付いた雲と星団 ----
    float brightening = 1.0f;    // 明るい雲と星団が円盤の光に加える重み

    [unroll] for(int feature = 0; feature < 16; ++feature)
    {
        const float weight = FeatureWeight(longitude, height, MILKY_WAY_FEATURES[feature]);

        if(MILKY_WAY_FEATURES[feature].strength_ < 0.0f) {
            opticalDepth += -MILKY_WAY_FEATURES[feature].strength_ * weight;    // 暗い雲は光学的深度としての加算
        }
        else {
            brightening += MILKY_WAY_FEATURES[feature].strength_ * weight;    // 明るい雲は光の倍率としての加算
        }
    }

    //---- グレートリフト: 銀河中心からはくちょう座まで帯を割る筋 ----
    // 銀河中心では銀河面の北側から始まり、はくちょう座へ行くにつれて面へ沈んでゆく。厚みは霞の
    // 流れる場で揺らがせ、裂けた雲のような見た目にする
    if(longitude > -14.0f && longitude < 88.0f) {
        const float progress  = (longitude + 14.0f) / 102.0f;                                      // 筋に沿った位置（0〜1）
        const float endFade   = sin(progress * PI);                                                // 両端で消える係数
        const float lane      = 2.6f * (1.0f - progress) * (1.0f - progress) - 1.2f * progress;    // グレートリフトの中心の高さ（度）
        const float thickness = 2.4f * (0.65f + 0.8f * haze);                                      // 揺らいだ厚み（度）
        const float distance  = (height - lane) / thickness;                                       // グレートリフトの中心から見た正規化した隔たり

        opticalDepth += 0.85f * endFade * exp(-distance * distance);
    }

    //---- 石炭袋（Coalsack）: 空で最も暗い雲 ----
    // 銀河中心を周回した反対側の帯に開いた、丸い穴
    {
        const float offsetLongitude = (longitude - 303.0f) / (3.6f * (0.7f + 0.6f * haze));    // 中心からの経度隔たり（揺らした正規化した距離）
        const float offsetLatitude  = latitude / (2.6f * (0.7f + 0.6f * haze));                // 中心からの緯度隔たり（揺らした正規化した距離）

        opticalDepth += 0.95f * exp(-(offsetLongitude * offsetLongitude + offsetLatitude * offsetLatitude));
    }

    //---- 円盤: 星の 2 層 ----
    // 若い青白い星の薄い円盤が、古い黄色い星の厚くて暗い円盤の上に重なる。どちらも、視線が外側の
    // 円盤に沿って走る所で膨らみ、棒状の構造に沿って沈む。どちらも歪んだ面からの高さで測る
    const float thinDisc  = BandProfile(height, 4.3f + 1.5f * outward);             // 薄い円盤。若い星
    const float thickDisc = 0.42f * BandProfile(height, 12.0f + 4.0f * outward);    // 厚い円盤。古い星。明るさは薄い円盤の 0.42 倍

    //---- 分解できない星の雲と、雲を作る粒 ----
    // 1 つ目の場の粗いオクターブの値が大きい所に雲ができ、雲の中は細かいオクターブの値によって細い
    // 塊へ分割される。帯の構造は数度から 1 度未満まである。1 つ目の場の上限側を帯の外へ持ち上げると、
    // M24 や楯座の星雲のような星雲が飛び出す。硬い閾値にすると雲が粒になり、粒の輪郭に沿ってノイズの
    // 細かい筋だけが残るため、持ち上げは柔らかい
    //
    // 2 つ目の場は粒そのもの。帯の光は有限個の分解できない星の総和なので、小さな領域ほど数える
    // 星が減ってゆらぐ割合が大きい。1 つ目の場のようにオクターブごとに減衰させず、どの
    // スケールでもほぼ等しい強さの場になり、モデルできる最も細かい構造まで帯に粒状の構造が
    // 残る。粗い雲の上に滑らかな光の層だけの状態では終わらない
    const float clouds = BandNoise(longitude, height, 24, 6, 6.0f, 0.8f);     // 星の雲の塊の場（0〜1）
    const float grain  = BandNoise(longitude, height, 192, 3, 2.0f, 0.9f);    // 雲の中の粒の場（0〜1）

    float disc = centreWeight * (thinDisc + thickDisc);

    disc *= 1.0f + 0.55f * (clouds * 2.0f - 1.0f);              // 雲の塊と、その間の谷
    disc *= 1.0f + 0.60f * smoothstep(0.55f, 0.90f, clouds);    // 塊の中の内側の塊
    disc *= 1.0f + 0.35f * (grain * 2.0f - 1.0f);               // 雲を作る粒
    disc *= brightening;                                        // 名前の付いた明るい雲

    //---- バルジ: 古い星のレンズ状の塊 ----
    // 棒状の構造に沿って広く、直角に細い。棒の方向は銀河中心の少し周りを回った方に傾く
    // グレートリフトに割られた銀河面の割れ目の手前が最も明るく、目視の空の金色の塊として見える
    const float barTilt   = 22.0f * DEGREES_TO_RADIANS;                           // 棒状の構造の傾き（ラジアン）
    const float alongBar  = longitude * cos(barTilt) + height * sin(barTilt);     // 棒に沿った位置（度）
    const float acrossBar = -longitude * sin(barTilt) + height * cos(barTilt);    // 棒に直角な位置（度）
    const float bulgeWeight =
        exp(-(alongBar * alongBar / 361.0f + acrossBar * acrossBar / 49.0f));    // バルジの重み。棒方向 19 度、直角方向 7 度の楕円のガウス
    const float bulge = 1.90f * bulgeWeight;                                     // バルジの光の強さ

    //---- 塵はそのすべての手前にある ----
    // 届く光は塵の層を抜けた分だけ。塵は青い光を吸収して最も多く減らすので、
    // 層を抜けた光は赤くなる
    const float3 extinction = exp(-opticalDepth * float3(1.0f, 1.35f, 1.87f));    // [xyz]: R, G, B の波長ごとの塵の透過率

    //---- 銀河面の光を夜空に加える ----
    // 銀河面の形は BAND_SCALE を掛ける前の最大強度のまま保たれ、明るさの倍率だけが
    // BAND_SCALE の値になる
    const float3 added = (BAND_SCALE * (disc + bulge)).xxx * extinction;    // 銀河面が夜空に加える光。塵による減衰は掛かり済み

    //---- 銀河面が加える光の色 ----
    // 帯は星の集団が古い所で暖かく、星が最近形成された所で青白くなる。若い星の集団は雲の塊の
    // ところにあり、塊の間の光の層は古い集団。色は場全体ではなく塊の所の値で計算されるため、帯は
    // 暖かい中に青白い雲が浮かび、一様な流れにはならない。バルジも古いので暖かく、若い集団の割合は
    // バルジ自身の重みぶんだけ減らして計算する
    const float  youngKnot     = smoothstep(0.55f, 0.88f, clouds);                             // 雲の塊が若い星の集団にある度合い（0〜1）
    const float  youngFraction = saturate(0.10f + 0.85f * youngKnot - 0.50f * bulgeWeight);    // 加える光のうち若い青白い星の割合（0〜1）
    const float3 addedColour =
        lerp(float3(1.30f, 1.00f, 0.72f), float3(0.86f, 1.00f, 1.20f), youngFraction);    // 加える光の色。暖かい古い集団から青白い若い集団まで

    //---- 銀河面の光の背景になる平滑な夜空 ----
    // 背景は 1。マップには夜空自身の明るさの倍率が書かれるので、帯から離れた空は実測の物理値
    // のままの空の明るさになり、その上の帯が銀河自身の光になる。ハローの大きなスケールのゆらぎ
    // は、空が一色にならないぶんだけ残す
    const float  background   = 1.0f + 0.16f * (ValueNoise(longitude, latitude, 3, 12) - 0.5f);    // 銀河ハローのゆらぎを乗せた夜空の明るさの倍率（0.92〜1.08）
    const float3 nightSkyTint = float3(0.90f, 1.02f, 1.23f);                                       // 夜空の背景色。明度がほぼ保たれたままの青みを含む中立色

    NightSkySample nightSky = (NightSkySample)0;

    nightSky.tint_ = nightSkyTint * background + addedColour * added;    // マップの RGB。平滑な夜空を 1 とした色の倍率に帯の光を足し込んだ値
    nightSky.dust_ = exp(-opticalDepth);                                 // 塵の透過率単体。背後を通過する光の減衰に掛けられる値
    return nightSky;
}

//! 1つのグループの縦と横のスレッド数。PostProcess.cpp の MILKY_WAY_GROUP_SIZE と同じ値にする
static const uint GROUP_SIZE = 8;

//! [u0]: 天の川の全天の地図。横が銀河経度、縦が銀河緯度
RWTexture2D<float4> milkyWayMap : register(u0);

[numthreads(GROUP_SIZE, GROUP_SIZE, 1)]
void main(uint3 texel : SV_DispatchThreadID)
{
    uint widthTexels  = 0;
    uint heightTexels = 0;
    milkyWayMap.GetDimensions(widthTexels, heightTexels);
    if(texel.x >= widthTexels || texel.y >= heightTexels) {
        return;
    }

    // 授業の vs_milky_way.fx は、画面の下を uv.y = 0 にしていた。同じ地図にするため、縦を逆にして同じ uv を作る
    const float2 uv = float2((texel.x + 0.5f) / widthTexels, 1.0f - (texel.y + 0.5f) / heightTexels);

    const float longitude = 180.0f - uv.x * 360.0f;
    const float latitude  = uv.y * 180.0f - 90.0f;

    const NightSkySample nightSky = ComputeNightSky(longitude, latitude);

    milkyWayMap[texel.xy] = float4(nightSky.tint_, nightSky.dust_);
}
