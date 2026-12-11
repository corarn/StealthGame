//----------------------------------------------------------------------------
//! @file  GameScene.cpp
//! @brief ゲーム本編のシーン GameScene の実装
//----------------------------------------------------------------------------
#include "GameScene.h"

#include "../../gameobject/gameobject.h"
#include "../../system/SceneClassFactory.h"
#include "../../main.h"
#include "../../system/renderer.h"

#include "../camera/FollowCamera.h"
#include "../input/LookController.h"
#include "../lighting/DirectionalLight.h"
#include "../objects/Enemy.h"
#include "../objects/GameFlow.h"
#include "../objects/PatrolRouteLibrary.h"
#include "../objects/Player.h"
#include "../objects/Stage.h"
#include "../objects/StageLayout.h"

#include "../../tools/PatrolEditor.h"

// 文字列 "GameScene" からこのクラスを生成するための登録
// ヘッダーに書くと、include した cpp の数だけ登録されるため cpp に置く
REGISTER_CLASS(GameScene)

namespace
{
    //============================================================================
    //! @name プレイヤーの出現
    //============================================================================
    //!@{

    //! stage.json の playerSpawn.pos の値。ステージの南西の角にある入口
    constexpr Vector3 PLAYER_SPAWN_POSITION = Vector3(-41.0f, 0.0f, -31.0f);

    //! stage.json の playerSpawn.yaw の値。入口からステージの中央へ向く角度
    constexpr float PLAYER_SPAWN_YAW_RAD = DirectX::XMConvertToRadians(45.0f);

    //!@}
    //============================================================================
    //! @name 敵の出現
    //============================================================================
    //!@{

    //! stage.json の patrols にある Yard_A の、1つ目の点。巡回の道を歩くとき、この点から歩き出す
    constexpr Vector3 ENEMY_SPAWN_POSITION = Vector3(-36.2f, 0.0f, -23.0f);

    //! Yard_A で、1つ目の点から2つ目の点 (-29.0, 0.0, -23.0) へ向かう +X の角度
    //! 巡回の道で最初に歩き出す向きと同じ
    constexpr float ENEMY_SPAWN_YAW_RAD = DirectX::XMConvertToRadians(90.0f);

    //!@}

    //! 作品の名前。ロゴの画像ができるまで使う、仮の文字
    constexpr const char* TITLE_NAME_TEXT = "ステルスゲーム";

    //! 作品の名前の下に出す、始め方の案内
    constexpr const char* START_PROMPT_TEXT = "Enter でスタート";

    //! 失敗のあとに出す見出し
    //! 「見つかった」ではなくこの文字にするのは、見つかっても終わらない遊び方に変えたあとも使えるため
    constexpr const char* GAME_OVER_TEXT = "GAME OVER";

    //! 失敗のあとに出す、次に押すキーの案内
    constexpr const char* RETRY_PROMPT_TEXT = "R でリトライ / Enter でタイトルへ";

    //! 失敗がひと目でわかる赤。#FF0000 より明るく柔らかくして、暗い画面の上でも目に痛くない色にする
    const D2D1_COLOR_F GAME_OVER_TEXT_COLOR = D2D1::ColorF(0xE05555);

    //! 見出しは大きく、案内は見出しより目立たない大きさにする
    constexpr float LARGE_TEXT_FONT_SIZE_PX = 96.0f;
    constexpr float SMALL_TEXT_FONT_SIZE_PX = 36.0f;

    //! 文字を描く範囲。横幅いっぱいにすると、中央そろえの文字は画面の真ん中に描かれる
    constexpr float SCREEN_WIDTH_PX   = static_cast<float>(SCREEN_WIDTH);
    const D2D1_RECT_F UPPER_TEXT_AREA = D2D1::RectF(0.0f, 220.0f, SCREEN_WIDTH_PX, 340.0f);
    const D2D1_RECT_F LOWER_TEXT_AREA = D2D1::RectF(0.0f, 440.0f, SCREEN_WIDTH_PX, 500.0f);

    //! 画面全体の範囲。失敗のあとに暗くするときに使う
    constexpr float   SCREEN_HEIGHT_PX = static_cast<float>(SCREEN_HEIGHT);
    const D2D1_RECT_F SCREEN_AREA      = D2D1::RectF(0.0f, 0.0f, SCREEN_WIDTH_PX, SCREEN_HEIGHT_PX);

    //! 失敗のあとに画面へ重ねる、半透明の黒
    //! 不透明さ 0.70 は仮の値。暗くしても、見つかった場所がうっすら見える値にする
    const D2D1_COLOR_F FAILED_DARKEN_COLOR = D2D1::ColorF(D2D1::ColorF::Black, 0.70f);

    //! 敵がプレイヤーを見つけたときに、敵の頭の上に出す印
    constexpr const char* DETECTED_MARK_TEXT = "!";

    //! 印の文字の大きさ。720px の画面で、印の高さが約 31px になる値
    //! 文字の大きさの約 7 割が印の高さになるため、31px ÷ 0.7 で約 44px
    constexpr float DETECTED_MARK_FONT_SIZE_PX = 44.0f;

    //! 見つかったことが一目でわかるオレンジ色。雪の白と夜の青のどちらとも違う色
    const D2D1_COLOR_F DETECTED_MARK_COLOR = D2D1::ColorF(0xF2A93B);

    //! 印を描く範囲の、横幅の半分と高さ。文字が切れないよう、文字の大きさより少し大きくする
    constexpr float DETECTED_MARK_AREA_HALF_WIDTH_PX = 40.0f;
    constexpr float DETECTED_MARK_AREA_HEIGHT_PX     = 60.0f;

    //! 左右の真ん中にそろえて描く文字の設定
    //! MelodyLine-free は大文字の英語・ひらがな・漢字の形が空のため、全部の形がある NotoSansJP-Black を使う
    FontData MakeCenteredFont(float fontSizePx)
    {
        FontData fontData;
        // FontName::Google は、DirectWrite.h の GetDefaultFontPaths で NotoSansJP-Black.otf を指す
        fontData.font          = FontList::FontName::Google;
        fontData.fontSize      = fontSizePx;
        fontData.textAlignment = DWRITE_TEXT_ALIGNMENT_CENTER;
        return fontData;
    }

}    // namespace

//----------------------------------------------------------------------------
//! シーンに切り替えたときの準備
//----------------------------------------------------------------------------
void GameScene::Init()
{
    // Enter を押したフレームのうちに、プレイヤーと敵の Update でプレイ中と読めるようにする
    // SceneBase::Update ではレイヤー 0 から順に Update が呼ばれるため、レイヤー 0 に入れる
    AddGameObject<GameFlow>(/* layer = */ 0);

    // SceneBase::Draw では、レイヤー 0 から順に Draw が呼ばれる
    // 視点と光は、何かを描く前に GPU へ送る必要があるため、見える物はレイヤー 1 以降に入れる
    LookController* lookController = AddGameObject<LookController>(/* layer = */ 0);
    AddGameObject<FollowCamera>      (/* layer = */ 0);
    AddGameObject<DirectionalLight>  (/* layer = */ 0);
    AddGameObject<Stage>             (/* layer = */ 1);
    AddGameObject<StageLayout>       (/* layer = */ 1);
    AddGameObject<PatrolRouteLibrary>(/* layer = */ 1);
    Player* player = AddGameObject<Player>(/* layer = */ 1);
    Enemy*  enemy  = AddGameObject<Enemy> (/* layer = */ 1);

    const SRT playerSpawnSrt
    {
        .rot = Vector3(0.0f, PLAYER_SPAWN_YAW_RAD, 0.0f),    // y 軸まわりの回転だけで、体は傾けない
        .pos = PLAYER_SPAWN_POSITION,                        // 足元の位置。y は床の高さ 0
    };
    player->setSRT(playerSpawnSrt);

    // 見る向きをプレイヤーと同じ向きから始め、カメラがプレイヤーの真後ろから映し始めるようにする
    // 出てくる向きはこのシーンで決めるため、見る向きもここで渡す
    lookController->SetYawRad(PLAYER_SPAWN_YAW_RAD);

    const SRT enemySpawnSrt
    {
        .rot = Vector3(0.0f, ENEMY_SPAWN_YAW_RAD, 0.0f),    // y 軸まわりの回転だけで、体は傾けない
        .pos = ENEMY_SPAWN_POSITION,                        // 足元の位置。y は床の高さ 0
    };
    enemy->setSRT(enemySpawnSrt);

    // 巡回の道を置く・直すエディター。線を全部の物の後に描くため、一番後ろのレイヤー 3 に入れる
    AddGameObject<PatrolEditor>(/* layer = */ 3);

    InitTextWriters();
}

//----------------------------------------------------------------------------
//! 1フレームぶんの、シーン内の状態の更新
//----------------------------------------------------------------------------
void GameScene::Update(std::uint64_t deltaTimeMicrosec)
{
    // ゲームオブジェクトの更新と、追加待ちの反映は、SceneBase::Update の中にある。GameScene だけの処理より先に呼ぶ
    // 呼び忘れた場合、ゲームオブジェクトの Update が1回も呼ばれない
    SceneBase::Update(deltaTimeMicrosec);

    // 何で失敗になるかを1か所で読めるように、失敗の条件はシーンの Update に書く
    GameFlow*    gameFlow = GetGameObject<GameFlow>();
    const Enemy* enemy    = GetGameObject<Enemy>();
    if (gameFlow != nullptr && enemy != nullptr && enemy->HasDetectedPlayer())
    {
        gameFlow->NotifyPlayerSpotted();
    }
}

//----------------------------------------------------------------------------
//! ゲームオブジェクトの描画
//----------------------------------------------------------------------------
void GameScene::Draw(std::uint64_t deltaTimeMicrosec)
{
    // ゲームオブジェクトは SceneBase::Draw で描く。後から描いた物が手前に重なるため、GameScene だけの描画より先に呼ぶ
    SceneBase::Draw(deltaTimeMicrosec);

    const GameFlow* gameFlow = GetGameObject<GameFlow>();
    if (gameFlow == nullptr)
    {
        return;
    }
    switch (gameFlow->GetState())
    {
    case GameFlow::State::Title:
        DrawTitleText();
        break;

    case GameFlow::State::Playing:
        DrawDetectedMark();
        break;

    case GameFlow::State::Spotted:
        DrawDetectedMark();
        break;

    case GameFlow::State::Failed:
        DrawDetectedMark();
        DarkenScreen();
        DrawGameOverText();
        break;

    default:
        break;
    }
}

//----------------------------------------------------------------------------
//! シーンを抜けるときのリソースの解放
//----------------------------------------------------------------------------
void GameScene::Dispose()
{
    // シーンを抜けたあとに、使わないフォントを読み込んだままにしないため
    m_largeTextWriter.Shutdown();
    m_smallTextWriter.Shutdown();
    m_detectedMarkWriter.Shutdown();
    m_gameOverTextWriter.Shutdown();
}

//----------------------------------------------------------------------------
//! 画面に重ねる文字のフォントを読み込む
//----------------------------------------------------------------------------
void GameScene::InitTextWriters()
{
    // SetFont は、Init でフォントを読み込んだあとでないと失敗する
    m_largeTextWriter.Init(Renderer::GetSwapChain());
    m_largeTextWriter.SetFont(MakeCenteredFont(LARGE_TEXT_FONT_SIZE_PX));

    m_smallTextWriter.Init(Renderer::GetSwapChain());
    m_smallTextWriter.SetFont(MakeCenteredFont(SMALL_TEXT_FONT_SIZE_PX));

    FontData detectedMarkFont = MakeCenteredFont(DETECTED_MARK_FONT_SIZE_PX);
    detectedMarkFont.Color    = DETECTED_MARK_COLOR;
    m_detectedMarkWriter.Init(Renderer::GetSwapChain());
    m_detectedMarkWriter.SetFont(detectedMarkFont);

    FontData gameOverFont = MakeCenteredFont(LARGE_TEXT_FONT_SIZE_PX);
    gameOverFont.Color    = GAME_OVER_TEXT_COLOR;
    m_gameOverTextWriter.Init(Renderer::GetSwapChain());
    m_gameOverTextWriter.SetFont(gameOverFont);
}

//----------------------------------------------------------------------------
//! 作品の名前と、始め方の案内を描く
//----------------------------------------------------------------------------
void GameScene::DrawTitleText()
{
    m_largeTextWriter.DrawString(TITLE_NAME_TEXT,   UPPER_TEXT_AREA);
    m_smallTextWriter.DrawString(START_PROMPT_TEXT, LOWER_TEXT_AREA);
}

//----------------------------------------------------------------------------
//! 敵がプレイヤーを見つけている間、敵の頭の上に印を描く
//----------------------------------------------------------------------------
void GameScene::DrawDetectedMark()
{
    const Enemy*        enemy        = GetGameObject<Enemy>();
    const FollowCamera* followCamera = GetGameObject<FollowCamera>();
    if (enemy == nullptr || followCamera == nullptr || !enemy->HasDetectedPlayer())
    {
        return;
    }

    // 敵がカメラの後ろにいるときは、画面に映らないため描かない
    Vector2 markBottomPx = Vector2(0.0f, 0.0f);
    if (!followCamera->ProjectToScreen(enemy->GetAboveHeadPosition(), &markBottomPx))
    {
        return;
    }

    // DrawString は範囲の上の端から文字を並べるため、範囲の高さを1行ぶんにして、印の下の端を頭の上に合わせる
    const D2D1_RECT_F markArea = D2D1::RectF(
        markBottomPx.x - DETECTED_MARK_AREA_HALF_WIDTH_PX,
        markBottomPx.y - DETECTED_MARK_AREA_HEIGHT_PX,
        markBottomPx.x + DETECTED_MARK_AREA_HALF_WIDTH_PX,
        markBottomPx.y);
    m_detectedMarkWriter.DrawString(DETECTED_MARK_TEXT, markArea, D2D1_DRAW_TEXT_OPTIONS_NONE, /* shadow = */ true);
}

//----------------------------------------------------------------------------
//! 失敗のあとに、ステージの絵を暗くして、上に重ねる文字を読みやすくする
//----------------------------------------------------------------------------
void GameScene::DarkenScreen()
{
    // FillRect は、どの DirectWrite から呼んでも同じ画面に描くため、文字を描く物を使い回す
    m_largeTextWriter.FillRect(SCREEN_AREA, FAILED_DARKEN_COLOR);
}

//----------------------------------------------------------------------------
//! 失敗したことと、次に押すキーを、暗くした画面の上に描く
//----------------------------------------------------------------------------
void GameScene::DrawGameOverText()
{
    m_gameOverTextWriter.DrawString(GAME_OVER_TEXT,    UPPER_TEXT_AREA);
    m_smallTextWriter.DrawString   (RETRY_PROMPT_TEXT, LOWER_TEXT_AREA);
}