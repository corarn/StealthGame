//----------------------------------------------------------------------------
//! @file  GameScene.cpp
//! @brief ゲーム本編のシーン GameScene の実装
//----------------------------------------------------------------------------
#include "GameScene.h"

#include "../../gameobject/gameobject.h"       // m_gameobjects の std::unique_ptr<GameObject> の破棄に必要
#include "../../system/SceneClassFactory.h"    // REGISTER_CLASS

#include "../camera/FollowCamera.h"            // AddGameObject<FollowCamera> で作るため
#include "../lighting/DirectionalLight.h"      // AddGameObject<DirectionalLight> で作るため
#include "../objects/Player.h"                 // AddGameObject<Player> で作るため

// 文字列 "GameScene" からこのクラスを生成するための登録
// ヘッダーに書くと、include した cpp の数だけ登録されるため cpp に置く
REGISTER_CLASS(GameScene)

//----------------------------------------------------------------------------
//! シーンに切り替えたときの準備
//----------------------------------------------------------------------------
void GameScene::Init()
{
    // SceneBase::Draw はレイヤー 0 から順に呼ぶ。視点と光は何かを描く前に GPU へ送る必要があるため、カメラと光はレイヤー 0 に入れ、見える物はレイヤー 1 以降に入れる
    AddGameObject<FollowCamera>(/* layer = */ 0);
    AddGameObject<DirectionalLight>(/* layer = */ 0);
    AddGameObject<Player>(/* layer = */ 1);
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
}