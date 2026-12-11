//----------------------------------------------------------------------------
//! @file  StageLayout.cpp
//! @brief stage.json から読んだステージの配置 StageLayout の実装
//----------------------------------------------------------------------------
#include "StageLayout.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iostream>

#include <nlohmann/json.hpp>

#include "../../system/DebugUI.h"
#include "../../system/LineDrawer.h"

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

    //! SetLineWidth に渡す太さ。箱は約 400 個あり、扇の線（0.05）と同じ太さでは画面が線で埋まる
    //! 0.02 は仮の値
    constexpr float LINE_WIDTH = 0.02f;

    //! 向こうが見えない箱の色。扇の黄色・オレンジ・赤と見分けられる水色
    constexpr Color OPAQUE_BOX_COLOR = Color(0.0f, 0.9f, 1.0f, 1.0f);

    //! フェンスや門のように、向こうが見える箱の色。視線をさえぎらない箱だと見分けられる灰色
    constexpr Color SEE_THROUGH_BOX_COLOR = Color(0.6f, 0.6f, 0.6f, 1.0f);

    //! ゴールの箱の色。当たり判定の箱の水色・灰色と、扇の黄色・オレンジ・赤と見分けられる緑
    constexpr Color GOAL_BOX_COLOR = Color(0.3f, 1.0f, 0.3f, 1.0f);

    //! ゴールの枠の太さ。扇の線と同じ 0.05 にして、当たり判定の箱の枠より目立たせる
    constexpr float GOAL_LINE_WIDTH = 0.05f;

    //!@}

    //----------------------------------------------------------------------------
    //! stage.json にある、数が3つの配列から作る Vector3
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
            .m_halfSize = ReadVector3(collider.at("half")),                              // stage.json の half。箱の大きさの半分で書かれている
            .m_yawRad   = DirectX::XMConvertToRadians(collider.at("yaw").get<float>()),  // stage.json では度で書かれているため、ラジアンに直す
            .m_isOpaque = collider.at("opaque").get<bool>(),                             // フェンスや門は false
        };

        return boxCollider;
    }

    //----------------------------------------------------------------------------
    //! stage.json の extraction から作る、ゴールの箱
    //! @param  [in] extraction center・half を持つ JSON のオブジェクト
    //! @return 回っていない箱
    //! @detail 2つのうち1つでも無いと、nlohmann::json の例外が投げられます。
    //----------------------------------------------------------------------------
    BoxCollider ReadGoalBox(const nlohmann::json& extraction)
    {
        const BoxCollider goalBox
        {
            .m_center   = ReadVector3(extraction.at("center")),
            .m_halfSize = ReadVector3(extraction.at("half")),
            .m_yawRad   = 0.0f,     // stage.json の extraction には yaw が無いため、回っていない箱にする
            .m_isOpaque = false,    // ゴールは視線をさえぎらない
        };

        return goalBox;
    }

    //----------------------------------------------------------------------------
    //! 2点を結ぶ線の描画
    //! @param  [in] start ワールド座標の始点
    //! @param  [in] end   ワールド座標の終点。start と同じ点は渡さない
    //! @param  [in] color OPAQUE_BOX_COLOR・SEE_THROUGH_BOX_COLOR・GOAL_BOX_COLOR のどれか
    //! @detail 2点を、始点と長さ1の向きと長さに直してから描きます。LineDrawerDraw の引数が、始点と向きと長さのためです。
    //!         TODO: SightSensor.cpp の DrawFanLine と同じ処理です。
    //!         2点を結ぶ線が3か所目で必要になったら、LineDrawer に2点を結ぶ関数を足して、まとめます。
    //----------------------------------------------------------------------------
    void DrawBoxLine(const Vector3& start, const Vector3& end, const Color& color)
    {
        Vector3 direction  = end - start;
        const float length = direction.Length();

        direction.Normalize();
        LineDrawerDraw(length, start, direction, color);
    }

    //----------------------------------------------------------------------------
    //! 箱の12本の辺を描く
    //! @param  [in] boxCollider 枠を描く箱。m_halfSize の X・Y・Z はどれも 0 より大きい
    //! @param  [in] color       OPAQUE_BOX_COLOR・SEE_THROUGH_BOX_COLOR・GOAL_BOX_COLOR のどれか
    //----------------------------------------------------------------------------
    void DrawBoxOutline(const BoxCollider& boxCollider, const Color& color)
    {
        // 回った箱の中心から、右・上・前の面までのベクトル
        // 右 (cos, 0, -sin) と前 (sin, 0, cos) は、BoxCollider の回転の決まりで回した X 軸と Z 軸の向き
        const float   sinYaw       = std::sin(boxCollider.m_yawRad);
        const float   cosYaw       = std::cos(boxCollider.m_yawRad);
        const Vector3 toRight      = Vector3(cosYaw, 0.0f, -sinYaw) * boxCollider.m_halfSize.x;
        const Vector3 toTop        = Vector3(0.0f, boxCollider.m_halfSize.y, 0.0f);
        const Vector3 toFront      = Vector3(sinYaw, 0.0f, cosYaw) * boxCollider.m_halfSize.z;
        const Vector3 bottomCenter = boxCollider.m_center - toTop;
        const Vector3 topCenter    = boxCollider.m_center + toTop;

        // 下の面と上の面で、4つの角を上から見て同じ回り順に並べる
        // 同じ番号の角が上下に並ぶため、i 番目どうしを結ぶと縦の辺になる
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

        // 1つの角につき、下の辺・上の辺・縦の辺の3本を描く。4つの角で12本の辺がそろう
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

    // stage.json の書き方が間違っていたり、必要な項目が無かったりすると、nlohmann::json の例外が投げられる
    // ゲームを止めずに箱が無いまま続けるため、ここで catch して理由を出す
    try
    {
        const nlohmann::json stage = nlohmann::json::parse(file);

        for (const nlohmann::json& collider : stage.at("colliders"))
        {
            m_boxColliders.push_back(ReadBoxCollider(collider));
        }

        m_goalBox    = ReadGoalBox(stage.at("extraction"));
        m_hasGoalBox = true;
    }
    catch (const nlohmann::json::exception& exception)
    {
        // 途中の箱で失敗した場合も、一部の壁だけがある状態にしないため、読んだ箱を全部消す
        m_boxColliders.clear();
        m_hasGoalBox = false;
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
//! F1 の調整モードのときだけ、当たり判定の箱の枠を線で描く
//----------------------------------------------------------------------------
void StageLayout::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    // 線の太さは、ほかの線の描画で変えられている場合があるため、描くたびに設定する
    // ゴールの枠は、遊ぶ人がどこまで入ればよいかを見るための線のため、調整モードでなくても描く
    if (m_hasGoalBox)
    {
        SetLineWidth(GOAL_LINE_WIDTH);
        DrawBoxOutline(m_goalBox, GOAL_BOX_COLOR);
    }

    // 当たり判定の箱の枠は、視線をさえぎる判定を目で確かめるための線で、遊ぶ人には見せない
    if (!DebugUI::IsVisible())
    {
        return;
    }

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
