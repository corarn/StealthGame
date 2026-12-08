//----------------------------------------------------------------------------
//! @file  Player.h
//! @brief プレイヤーが操作するキャラクター Player の宣言
//----------------------------------------------------------------------------
#pragma once

#include "Character.h"    // 基底クラス Character

#include <memory>         // 値メンバー m_renderer の型 std::unique_ptr

class CGmdlMeshRenderer;

//============================================================================
//! プレイヤーが操作するキャラクター
//============================================================================
class Player : public Character
{
public:
    //--------------------------------------------------------------
    //! @name 初期化
    //--------------------------------------------------------------
    //!@{

    //  所有者のシーンを指定した生成
    //! @param [in] owningScene このプレイヤーの所有者であるシーン。nullptr は渡さない
    explicit Player(SceneBase* owningScene);

    //  m_renderer の破棄。CGmdlMeshRenderer の完全な型が必要なため、定義は Player.cpp に置く
    virtual ~Player() override;

    //!@}
    //--------------------------------------------------------------
    //! @name Character の継承関数
    //--------------------------------------------------------------
    //!@{

    //  シーンに入ったときの準備
    virtual void Init() override;

    //  1フレームぶんの状態の更新
    //! @param [in] deltaTimeMicrosec 前のフレームからの経過時間（マイクロ秒）
    virtual void Update(std::uint64_t deltaTimeMicrosec) override;

    //  プレイヤーの描画
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Draw と同じ形にするための引数
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  シーンから消えるときの後片付け
    virtual void Dispose() override;

    //  歩く速さ・走る速さ・加速度・回る割合のスライダーの表示
    virtual void DrawDebugUI() override;

    //!@}
    //--------------------------------------------------------------
    //! @name 見た目
    //--------------------------------------------------------------
    //!@{

private:
    //! playerPBR.gmdl から作った描画用のデータ。読み込みに失敗した場合は nullptr のままで、何も描かない
    std::unique_ptr<CGmdlMeshRenderer> m_renderer = nullptr;

    //!@}
    //--------------------------------------------------------------
    //! @name 移動
    //--------------------------------------------------------------
    //!@{

    //--------------------------------------------------------------
    //! 1フレームぶんの移動の入力。キーの読み取りを ReadMoveInput の1か所にまとめ、Update ではこの値だけを読むための構造体
    //--------------------------------------------------------------
    struct MoveInput
    {
        //! 移動の向き。長さ1か、どのキーも押していない場合と、逆向きのキーだけを同時に押した場合は長さ0
        Vector3 m_direction = Vector3(0.0f, 0.0f, 0.0f);

        bool m_isWalking = false;    //!< true なら歩き、false なら走る
    };

    //  WASD キーと Shift キーからの、移動の入力の読み取り
    //! @return 移動の向きと、歩くかどうか
    MoveInput ReadMoveInput() const;

    //! 歩く速さ（メートル毎秒）。人がふだん歩く速さ（約1.4m/s）に合わせた。TODO: アニメーションを入れてから、足がすべって見えない速さに DrawDebugUI のスライダーで決め直す
    float m_walkSpeedPerSec = 1.4f;

    //! 走る速さ（メートル毎秒）。人が軽く走る（ジョギング）ときの約3m/s に合わせた。TODO: アニメーションを入れてから、足がすべって見えない速さに DrawDebugUI のスライダーで決め直す
    float m_runSpeedPerSec = 3.0f;

    //! 30 は、止まった状態から走る速さ 3m/s までが約 0.1 秒（60 フレーム毎秒で 6 フレーム）になる値
    //! TODO: アニメーションを入れてから、動き出しと止まり方が足の動きと合う値に DrawDebugUI のスライダーで決め直す
    float m_accelerationPerSec2 = 30.0f;

    //! 1フレームで、向きたい角度との差の何割回るか。0.4 では、90° の差が約 9 フレーム（約 0.14 秒）で 1° 未満になる
    //! TODO: 1フレームあたりの割合のため、1秒あたりのフレーム数が減ると、回る速さも遅くなる。アニメーションを入れてから DrawDebugUI のスライダーで決め直す
    float m_turnRatePerFrame = 0.4f;

    //!@}
};