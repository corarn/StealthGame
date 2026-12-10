//----------------------------------------------------------------------------
//! @file  Stage.h
//! @brief プレイヤーと敵が動き回るステージ Stage の宣言
//----------------------------------------------------------------------------
#pragma once

#include "../../gameobject/gameobject.h"    // 基底クラス GameObject

#include <memory>                           // 値メンバー m_renderer の型 std::unique_ptr

class CGmdlMeshRenderer;

//============================================================================
//! プレイヤーと敵が動き回るステージ
//! @detail 床・壁・物陰を1つのモデルにまとめて描きます。
//!         UE ではステージの部品ごとに StaticMeshActor を置きますが、ステージのモデルが1つのファイルなので、1つのゲームオブジェクトにまとめています。
//!         m_srt は、初期値（移動・回転なし）のまま使ってください。モデルの座標が、そのままワールドの座標になるように作ってあります。
//============================================================================
class Stage : public GameObject
{
public:
    //--------------------------------------------------------------
    //! @name 初期化
    //--------------------------------------------------------------
    //!@{

    //  所有者のシーンを指定した生成
    //! @param [in] owningScene このステージの所有者であるシーン。nullptr は渡さない
    explicit Stage(SceneBase* owningScene);

    //  m_renderer の破棄。CGmdlMeshRenderer の完全な型が必要なため、定義は Stage.cpp に置く
    virtual ~Stage() override;

    //!@}
    //--------------------------------------------------------------
    //! @name GameObject の継承関数
    //--------------------------------------------------------------
    //!@{

    //  シーンに入ったときの準備
    virtual void Init() override;

    //  1フレームぶんの状態の更新
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Update と同じ形にするための引数
    virtual void Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  ステージの描画
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Draw と同じ形にするための引数
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  シーンから消えるときの後片付け
    virtual void Dispose() override;

    //!@}
    //--------------------------------------------------------------
    //! @name 見た目
    //--------------------------------------------------------------
    //!@{

private:
    //! stagePBR.gmdl から作った描画用のデータ。読み込みに失敗した場合は nullptr のままで、何も描かない
    std::unique_ptr<CGmdlMeshRenderer> m_renderer = nullptr;

    //!@}
};
