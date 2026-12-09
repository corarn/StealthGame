//----------------------------------------------------------------------------
//! @file  StageLayout.cpp
//! @brief stage.json から読んだステージの配置 StageLayout の実装
//----------------------------------------------------------------------------
#include "StageLayout.h"

#include <array>       // std::array
#include <cmath>       // std::sin・std::cos
#include <cstddef>     // std::size_t
#include <fstream>     // std::ifstream
#include <iostream>    // std::cout・std::endl

#include <nlohmann/json.hpp>    // nlohmann::json

#include "../../system/DebugUI.h"       // DebugUI::IsVisible
#include "../../system/LineDrawer.h"    // LineDrawerDraw・SetLineWidth

namespace
{
    //============================================================================
    //! @name 配置のファイル
    //============================================================================
    //!@{

    //! 実行ファイルの作業フォルダからの相対パス。作業フォルダはモデルのパスと同じくプロジェクトのフォルダ
    constexpr const char* STAGE_FILE_PATH = "assets/level/stage.json";

    //!@}
    //============================================================================
    //! @name 箱の枠の見た目
    //============================================================================
    //!@{

    //! SetLineWidth に渡す太さ。箱は約 400 個あり、扇の線（0.05）と同じ太さでは画面が線で埋まるため細くする。0.02 は仮の値
    constexpr float LINE_WIDTH = 0.02f;

    //! 向こうが見えない箱の色。扇の黄色・オレンジ・赤と見分けられる水色
    constexpr Color OPAQUE_BOX_COLOR = Color(0.0f, 0.9f, 1.0f, 1.0f);

    //! フェンスや門のように、向こうが見える箱の色。視線をさえぎらない箱だと見分けられる灰色
    constexpr Color SEE_THROUGH_BOX_COLOR = Color(0.6f, 0.6f, 0.6f, 1.0f);

    //!@}

    //----------------------------------------------------------------------------
    //! stage.json の3つの数の配列から作る Vector3
    //! @param  [in] array 数が3つ並んだ JSON の配列。例：[-41.696, 2.0, -34.6]
    //! @return 配列の順に x・y・z を入れた Vector3
    //! @detail 数が2つ以下の配列や、数ではない要素があると、nlohmann::json の例外が投げられます。
    //----------------------------------------------------------------------------
    Vector3 ReadVector3(const nlohmann::json& array)
    {
        return Vector3(
            array.at(0).get<float>(),
            array.at(1).get<float>(),
            array.at(2).get<float>()
        );
    }

    //----------------------------------------------------------------------------
    //! stage.json の colliders の要素1つから作る BoxCollider
    //! @param  [in] collider center・half・yaw・opaque を持つ JSON のオブジェクト
    //! @return yaw を度からラジアンに直した BoxCollider
    //! @detail 4つのうち1つでも無いと、nlohmann::json の例外が投げられます。name は使わないため読みません。
    //----------------------------------------------------------------------------
    BoxCollider ReadBoxCollider(const nlohmann::json& collider)
    {
        const BoxCollider boxCollider
        {
            .m_center   = ReadVector3(collider.at("center")),                            // stage.json の center と同じワールド座標
            .m_halfSize = ReadVector3(collider.at("half")),                              // stage.json の half。箱の全体の大きさの半分の値で書かれている
            .m_yawRad   = DirectX::XMConvertToRadians(collider.at("yaw").get<float>()),  // stage.json では度で書かれているため、ラジアンに直す
            .m_isOpaque = collider.at("opaque").get<bool>(),                             // フェンスや門は false
        };

        return boxCollider;
    }

    //----------------------------------------------------------------------------
    //! 2点を結ぶ線の描画
    //! @param  [in] start ワールド座標の始点
    //! @param  [in] end   ワールド座標の終点。start と同じ点は渡さない
    //! @param  [in] color OPAQUE_BOX_COLOR か SEE_THROUGH_BOX_COLOR
    //! @detail LineDrawerDraw の引数は「始点・長さ1の向き・長さ」の形のため、2点をその形に直してから描きます。
    //!         TODO: SightSensor.cpp の DrawFanLine と同じ処理です。2点を結ぶ線が3か所目で必要になったら、LineDrawer に2点を結ぶ関数を足して、まとめます。
    //----------------------------------------------------------------------------
    void DrawBoxLine(const Vector3& start, const Vector3& end, const Color& color)
    {
        Vector3 direction  = end - start;
        const float length = direction.Length();

        direction.Normalize();
        LineDrawerDraw(length, start, direction, color);
    }

    //----------------------------------------------------------------------------
    //! 箱の12本の辺の描画
    //! @param  [in] boxCollider 枠を描く箱。m_halfSize の X・Y・Z はどれも 0 より大きい
    //! @param  [in] color       OPAQUE_BOX_COLOR か SEE_THROUGH_BOX_COLOR
    //----------------------------------------------------------------------------
    void DrawBoxOutline(const BoxCollider& boxCollider, const Color& color)
    {
        // 回った箱の、中心から右の面・上の面・前の面までのベクトル。右 (cos, 0, -sin) と前 (sin, 0, cos) は、キャラクターの rot.y と同じ決まりで回した X 軸と Z 軸の向き
        const float   sinYaw       = std::sin(boxCollider.m_yawRad);
        const float   cosYaw       = std::cos(boxCollider.m_yawRad);
        const Vector3 toRight      = Vector3(cosYaw, 0.0f, -sinYaw) * boxCollider.m_halfSize.x;
        const Vector3 toTop        = Vector3(0.0f, boxCollider.m_halfSize.y, 0.0f);
        const Vector3 toFront      = Vector3(sinYaw, 0.0f, cosYaw) * boxCollider.m_halfSize.z;
        const Vector3 bottomCenter = boxCollider.m_center - toTop;
        const Vector3 topCenter    = boxCollider.m_center + toTop;

        // 下の面と上の面の4つの角を、上から見て同じ回り順に並べる。同じ番号の角が上下に並ぶため、i 番目どうしを結ぶと縦の辺になる
        const std::array<Vector3, 4> bottomCorners = 
        {
            bottomCenter - toRight - toFront,
            bottomCenter + toRight - toFront,
            bottomCenter + toRight + toFront,
            bottomCenter - toRight + toFront,
        };
        const std::array<Vector3, 4> topCorners =
        {
            topCenter - toRight - toFront,
            topCenter + toRight - toFront,
            topCenter + toRight + toFront,
            topCenter - toRight + toFront,
        };

        // 1つの角につき、下の面の辺・上の面の辺・縦の辺の3本を描くと、4つの角で12本の辺がそろう
        for (std::size_t i = 0; i < bottomCorners.size(); ++i)
        {
            const std::size_t next = (i + 1) % bottomCorners.size();

            DrawBoxLine(bottomCorners[i], bottomCorners[next], color);
            DrawBoxLine(topCorners[i],    topCorners[next],    color);
            DrawBoxLine(bottomCorners[i], topCorners[i],       color);
        }
    }

}    // namespace

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
StageLayout::StageLayout(SceneBase* owningScene)
    : GameObject(owningScene)
{
}

//----------------------------------------------------------------------------
//! stage.json の読み込み。読めなかった場合は、理由をコンソールに出し、箱が1つも無いまま続ける
//----------------------------------------------------------------------------
void StageLayout::Init()
{
    std::ifstream file(STAGE_FILE_PATH);

    if (!file)
    {
        std::cout << "StageLayout: " << STAGE_FILE_PATH << " を開けなかった" << std::endl;
        return;
    }

    // stage.json の書き方が間違っていたり、必要な項目が無かったりすると、nlohmann::json の関数から例外が投げられる。ゲームを止めずに、箱が無いまま続けるため、ここで例外を catch して理由を出す
    try
    {
        const nlohmann::json stage = nlohmann::json::parse(file);

        for (const nlohmann::json& collider : stage.at("colliders"))
        {
            m_boxColliders.push_back(ReadBoxCollider(collider));
        }
    }
    catch (const nlohmann::json::exception& exception)
    {
        // 途中の箱で失敗した場合も、一部の壁だけがある状態にしないため、読んだ箱を全部消す
        m_boxColliders.clear();
        std::cout << "StageLayout: " << STAGE_FILE_PATH << " を読めなかった: " << exception.what() << std::endl;
    }
}

//----------------------------------------------------------------------------
//! 配置は動かないため何もしない。GameObject で = 0 のため書く
//----------------------------------------------------------------------------
void StageLayout::Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
}

//----------------------------------------------------------------------------
//! F1 の調整モードのときだけ、当たり判定の箱の枠の線の描画
//----------------------------------------------------------------------------
void StageLayout::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    // 箱の枠は、視線をさえぎる判定を目で確かめるための線で、遊ぶ人には見せない
    if (!DebugUI::IsVisible())
    {
        return;
    }

    // 線の太さは、ほかの線の描画で変えられている場合があるため、描くたびに設定する
    SetLineWidth(LINE_WIDTH);

    for (const BoxCollider& boxCollider : m_boxColliders)
    {
        const Color color = boxCollider.m_isOpaque ? OPAQUE_BOX_COLOR : SEE_THROUGH_BOX_COLOR;

        DrawBoxOutline(boxCollider, color);
    }
}

//----------------------------------------------------------------------------
//! シーンから消えるときの後片付け。GameObject で = 0 のため書くが、解放するものは無い
//----------------------------------------------------------------------------
void StageLayout::Dispose()
{
}

//----------------------------------------------------------------------------
//! stage.json の colliders に書かれた、当たり判定の箱の一覧
//----------------------------------------------------------------------------
const std::vector<BoxCollider>& StageLayout::GetBoxColliders() const
{
    return m_boxColliders;
}
