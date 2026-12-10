//----------------------------------------------------------------------------
//! @file  PatrolRouteLibrary.h
//! @brief 巡回の道をまとめて持つ PatrolRouteLibrary の宣言
//----------------------------------------------------------------------------
#pragma once

#include "../../gameobject/gameobject.h"    // 基底クラス GameObject
#include "PatrolRoute.h"                    // 値メンバー m_routes の要素の型 PatrolRoute

#include <vector>    // 値メンバー m_routes の型 std::vector

//============================================================================
//! 巡回の道をまとめて持ち、名前で探せるようにするオブジェクト
//! @detail 道のファイルは、敵ごとに読まず、このオブジェクトで1回だけ読みます。
//!         敵の側では、シーンからこのオブジェクトを見つけて、道を名前で探します。
//!         シーンから GetGameObject で見つけられるように、GameObject を継承しています。
//============================================================================
class PatrolRouteLibrary : public GameObject
{
public:
    //--------------------------------------------------------------
    //! @name 初期化
    //--------------------------------------------------------------
    //!@{

    //  所有者のシーンを指定した生成
    //! @param [in] owningScene このオブジェクトの所有者であるシーン。nullptr は渡さない
    explicit PatrolRouteLibrary(SceneBase* owningScene);

    //!@}
    //--------------------------------------------------------------
    //! @name GameObject の継承関数
    //--------------------------------------------------------------
    //!@{

    //  patrols.json の読み込み
    //! @detail 読み込みに失敗したときは、原因をコンソールに出し、道が0本のまま続けます。
    virtual void Init() override;

    //  道はゲームの途中で変わらないため、何もしない
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Update と同じ形にするための引数
    virtual void Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  道には見た目が無いため、何も描かない
    //! @param [in] deltaTimeMicrosec (未使用) GameObject::Draw と同じ形にするための引数
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;

    //  シーンから消えるときの後片付け
    virtual void Dispose() override;

    //  道の名前と点の数を、読み込んだ道ごとに表示する
    virtual void DrawDebugUI() override;

    //!@}
    //--------------------------------------------------------------
    //! @name 取得
    //--------------------------------------------------------------
    //!@{

    //  名前が一致する道の検索
    //! @param  [in] name patrols.json の name と同じ文字列。大文字と小文字は区別する
    //! @return 見つかった道。見つからないときは nullptr
    //! @detail 同じ名前の道が2本以上あるときは、ファイルで先に書かれた道を返します。
    //!         返した道は、このオブジェクトがシーンから消えるまで使えます。
    const PatrolRoute* FindRoute(const std::string& name) const;

    //!@}
    //--------------------------------------------------------------
    //! @name 道
    //--------------------------------------------------------------
    //!@{

private:
    //! patrols.json に書かれた順に並んだ道
    //! Init のあとは足したり消したりしない
    //! 要素を足すと、FindRoute で返したポインターが使えなくなることがあるため
    std::vector<PatrolRoute> m_routes = {};

    //!@}
};
