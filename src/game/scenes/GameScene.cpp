//----------------------------------------------------------------------------
//! @file  GameScene.cpp
//! @brief ゲーム本編のシーン GameScene の実装
//----------------------------------------------------------------------------
#include "GameScene.h"

#include "../../gameobject/gameobject.h"       // m_gameobjects の std::unique_ptr<GameObject> の破棄に必要
#include "../../system/SceneClassFactory.h"    // REGISTER_CLASS

#include "../camera/FollowCamera.h"            // AddGameObject<FollowCamera> で作るため
#include "../input/LookController.h"           // AddGameObject<LookController> で作るため
#include "../lighting/DirectionalLight.h"      // AddGameObject<DirectionalLight> で作るため
#include "../objects/Enemy.h"                  // AddGameObject<Enemy> で作るため
#include "../objects/Player.h"                 // AddGameObject<Player> で作るため
#include "../objects/Stage.h"                  // AddGameObject<Stage> で作るため
#include "../objects/StageLayout.h"            // AddGameObject<StageLayout> で作るため

#include "../../tools/PatrolEditor.h"          // AddGameObject<PatrolEditor> で作るため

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

    //! stage.json の patrols の Yard_A の1つ目の点。巡回の道を歩くとき、この点から歩き出す
    constexpr Vector3 ENEMY_SPAWN_POSITION = Vector3(-36.2f, 0.0f, -23.0f);

    //! Yard_A の2つ目の点 (-29.0, 0.0, -23.0) のある +X の向きの角度。巡回の道で最初に歩き出す向きと同じ
    constexpr float ENEMY_SPAWN_YAW_RAD = DirectX::XMConvertToRadians(90.0f);

    //!@}

}    // namespace

//----------------------------------------------------------------------------
//! シーンに切り替えたときの準備
//----------------------------------------------------------------------------
void GameScene::Init()
{
    // SceneBase::Draw では、レイヤー 0 から順に Draw が呼ばれる。視点と光は何かを描く前に GPU へ送る必要があるため、カメラと光はレイヤー 0 に入れ、見える物はレイヤー 1 以降に入れる
    // LookController は、Player の Update でこのフレームのマウスを反映した向きが読まれるよう、Player より先に Update が呼ばれるレイヤー 0 に入れる
    LookController* lookController = AddGameObject<LookController>(/* layer = */ 0);
    AddGameObject<FollowCamera>(/* layer = */ 0);
    AddGameObject<DirectionalLight>(/* layer = */ 0);
    AddGameObject<Stage>(/* layer = */ 1);
    AddGameObject<StageLayout>(/* layer = */ 1);
    Player* player = AddGameObject<Player>(/* layer = */ 1);
    Enemy*  enemy  = AddGameObject<Enemy>(/* layer = */ 1);

    const SRT playerSpawnSrt
    {
        .rot = Vector3(0.0f, PLAYER_SPAWN_YAW_RAD, 0.0f),    // y 軸まわりの回転だけで、体は傾けない
        .pos = PLAYER_SPAWN_POSITION,                        // 足元の位置。y は床の高さ 0
    };
    player->setSRT(playerSpawnSrt);

    // 見る向きをプレイヤーと同じ向きから始め、カメラがプレイヤーの真後ろから映し始めるようにする。出てくる向きはこのシーンで決めるため、見る向きもここで渡す
    lookController->SetYawRad(PLAYER_SPAWN_YAW_RAD);

    const SRT enemySpawnSrt
    {
        .rot = Vector3(0.0f, ENEMY_SPAWN_YAW_RAD, 0.0f),    // y 軸まわりの回転だけで、体は傾けない
        .pos = ENEMY_SPAWN_POSITION,                        // 足元の位置。y は床の高さ 0
    };
    enemy->setSRT(enemySpawnSrt);

    // 巡回の道を置く・直すエディター。F1 の窓が出ている間だけ動く。線は全部の物の後に描くため、一番後ろのレイヤー 3 に入れる
    AddGameObject<PatrolEditor>(/* layer = */ 3);
}

//----------------------------------------------------------------------------
//! 1フレームぶんのシーン内の状態の更新
//----------------------------------------------------------------------------
void GameScene::Update(std::uint64_t deltaTimeMicrosec)
{
    // ゲームオブジェクトの更新と追加待ちの反映は SceneBase::Update で行うため、GameScene だけの処理より先に呼ぶ。呼び忘れた場合、ゲームオブジェクトの Update が1回も呼ばれない
    SceneBase::Update(deltaTimeMicrosec);
}

//----------------------------------------------------------------------------
//! ゲームオブジェクトの描画
//----------------------------------------------------------------------------
void GameScene::Draw(std::uint64_t deltaTimeMicrosec)
{
    // ゲームオブジェクトの描画は SceneBase::Draw で行うため、GameScene だけの描画より先に呼ぶ。後から描いた物が手前に重なる
    SceneBase::Draw(deltaTimeMicrosec);
}

//----------------------------------------------------------------------------
//! シーンを抜けるときのリソースの解放
//----------------------------------------------------------------------------
void GameScene::Dispose()
{
    // GameScene だけで持つリソースは無いため、解放するものはない
}