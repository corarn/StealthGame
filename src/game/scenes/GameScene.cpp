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
    constexpr const char* TITLE_NAME_TEXT  = "ステルスゲーム";
    constexpr float TITLE_NAME_FONT_SIZE_PX = 96.0f;

    //! 作品の名前の下に出す、始め方の案内
    constexpr const char* START_PROMPT_TEXT  = "Enter でスタート";
    constexpr float START_PROMPT_FONT_SIZE_PX = 36.0f;

    //! 文字を描く範囲。横幅いっぱいにすると、中央そろえの文字は画面の真ん中に描かれる
    constexpr float SCREEN_WIDTH_PX = static_cast<float>(SCREEN_WIDTH);
    const D2D1_RECT_F TITLE_NAME_AREA   = D2D1::RectF(0.0f, 220.0f, SCREEN_WIDTH_PX, 340.0f);
    const D2D1_RECT_F START_PROMPT_AREA = D2D1::RectF(0.0f, 440.0f, SCREEN_WIDTH_PX, 500.0f);

    //! 左右の真ん中にそろえて描く、MelodyLine の文字の設定
    FontData MakeCenteredFont(float fontSizePx)
    {
        FontData fontData;
        fontData.font          = FontList::FontName::MelodyLine;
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
    AddGameObject<FollowCamera>(/* layer = */ 0);
    AddGameObject<DirectionalLight>(/* layer = */ 0);
    AddGameObject<Stage>(/* layer = */ 1);
    AddGameObject<StageLayout>(/* layer = */ 1);
    AddGameObject<PatrolRouteLibrary>(/* layer = */ 1);
    Player* player = AddGameObject<Player>(/* layer = */ 1);
    Enemy*  enemy  = AddGameObject<Enemy>(/* layer = */ 1);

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

    InitTitleText();
}

//----------------------------------------------------------------------------
//! 1フレームぶんの、シーン内の状態の更新
//----------------------------------------------------------------------------
void GameScene::Update(std::uint64_t deltaTimeMicrosec)
{
    // ゲームオブジェクトの更新と、追加待ちの反映は、SceneBase::Update の中にある。GameScene だけの処理より先に呼ぶ
    // 呼び忘れた場合、ゲームオブジェクトの Update が1回も呼ばれない
    SceneBase::Update(deltaTimeMicrosec);
}

//----------------------------------------------------------------------------
//! ゲームオブジェクトの描画
//----------------------------------------------------------------------------
void GameScene::Draw(std::uint64_t deltaTimeMicrosec)
{
    // ゲームオブジェクトは SceneBase::Draw で描く。後から描いた物が手前に重なるため、GameScene だけの描画より先に呼ぶ
    SceneBase::Draw(deltaTimeMicrosec);

    // タイトル中だけ、ステージの絵の上に文字を重ねる
    if (!GameFlow::IsPlayingIn(this))
    {
        DrawTitleText();
    }
}

//----------------------------------------------------------------------------
//! シーンを抜けるときのリソースの解放
//----------------------------------------------------------------------------
void GameScene::Dispose()
{
    // シーンを抜けたあとに、使わないフォントを読み込んだままにしないため
    m_titleNameWriter.Shutdown();
    m_startPromptWriter.Shutdown();
}

//----------------------------------------------------------------------------
//! タイトルの文字のフォントを読み込む
//----------------------------------------------------------------------------
void GameScene::InitTitleText()
{
    // SetFont は、Init でフォントを読み込んだあとでないと失敗する
    m_titleNameWriter.Init(Renderer::GetSwapChain());
    m_titleNameWriter.SetFont(MakeCenteredFont(TITLE_NAME_FONT_SIZE_PX));

    m_startPromptWriter.Init(Renderer::GetSwapChain());
    m_startPromptWriter.SetFont(MakeCenteredFont(START_PROMPT_FONT_SIZE_PX));
}

//----------------------------------------------------------------------------
//! 作品の名前と、始め方の案内を描く
//----------------------------------------------------------------------------
void GameScene::DrawTitleText()
{
    m_titleNameWriter.DrawString(TITLE_NAME_TEXT, TITLE_NAME_AREA);
    m_startPromptWriter.DrawString(START_PROMPT_TEXT, START_PROMPT_AREA);
}