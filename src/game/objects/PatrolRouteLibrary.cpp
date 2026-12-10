//----------------------------------------------------------------------------
//! @file  PatrolRouteLibrary.cpp
//! @brief 巡回の道をまとめて持つ PatrolRouteLibrary の実装
//----------------------------------------------------------------------------
#include "PatrolRouteLibrary.h"

#include <iostream>
#include <string>
#include <utility>

#include "../../system/CommonTypes.h"
#include "../../system/imgui/imgui.h"
#include "../../tools/PatrolFile.h"

namespace
{
    //============================================================================
    //! @name 読み込むファイル
    //============================================================================
    //!@{

    //! 実行ファイルの作業フォルダからの相対パス
    //! 場所を変えるときは、PatrolEditor.cpp の kPatrolFilePath も同じ値に直す
    constexpr const char* PATROL_FILE_PATH = "assets/level/patrols.json";

    //!@}

    //----------------------------------------------------------------------------
    //! ツールの点1つを、敵が歩く点の形に写す
    //! @param  [in] toolPoint patrol_tool::LoadFile で読んだ点
    //! @return 角度をラジアンに直した点
    //! @detail patrol_tool の型は、このファイルの中だけで使います。
    //!         patrol_tool の型が変わっても、直すのがこのファイルだけで済むようにするためです。
    //----------------------------------------------------------------------------
    PatrolPoint ConvertPoint(const patrol_tool::Point& toolPoint)
    {
        return PatrolPoint
        {
            .m_position    = toolPoint.pos,                                          // メートル。ファイルの値をそのまま使う
            .m_waitTimeSec = toolPoint.wait_sec,                                     // 秒。ファイルの値をそのまま使う
            .m_hasLookYaw  = toolPoint.has_look_yaw,                                 // false のときは、m_lookYawRad の値を使わない
            .m_lookYawRad  = DirectX::XMConvertToRadians(toolPoint.look_yaw_deg),    // 0 が +Z で、増えると +X の側へ回る決まりは、度のときと同じ
        };
    }

    //----------------------------------------------------------------------------
    //! ツールの進み方を、敵が使う進み方の形に写す
    //! @param  [in] toolLoopMode patrol_tool::LoadFile で読んだ進み方
    //! @return 同じ意味の PatrolRoute::LoopMode
    //----------------------------------------------------------------------------
    PatrolRoute::LoopMode ConvertLoopMode(patrol_tool::LoopMode toolLoopMode)
    {
        switch (toolLoopMode)
        {
        case patrol_tool::LoopMode::kCycle:
            return PatrolRoute::LoopMode::Cycle;
        case patrol_tool::LoopMode::kPingPong:
            return PatrolRoute::LoopMode::PingPong;
        }

        // patrol_tool::LoopMode に値が増えたときは、この行が実行される
        // 増えた値の case を、上の switch に足す
        return PatrolRoute::LoopMode::Cycle;
    }

    //----------------------------------------------------------------------------
    //! ツールの道1本を、敵が歩く道の形に写す
    //! @param  [in] toolRoute patrol_tool::LoadFile で読んだ道
    //! @return 点の角度をラジアンに直した道
    //----------------------------------------------------------------------------
    PatrolRoute ConvertRoute(const patrol_tool::Route& toolRoute)
    {
        std::vector<PatrolPoint> points{};
        points.reserve(toolRoute.points.size());
        for (const patrol_tool::Point& toolPoint : toolRoute.points)
        {
            points.push_back(ConvertPoint(toolPoint));
        }

        return PatrolRoute
        {
            .m_name     = toolRoute.name,                    // FindRoute で探すときの名前
            .m_points   = std::move(points),                 // ファイルに書かれた順。歩く順と同じ
            .m_loopMode = ConvertLoopMode(toolRoute.loop),    // 最後の点に着いたあとの進み方
        };
    }

}    // namespace

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
PatrolRouteLibrary::PatrolRouteLibrary(SceneBase* owningScene)
    : GameObject(owningScene)
{
}

//----------------------------------------------------------------------------
//! patrols.json の読み込み
//----------------------------------------------------------------------------
void PatrolRouteLibrary::Init()
{
    std::vector<patrol_tool::Route> toolRoutes{};
    std::string message{};    // 読み込みに失敗したときに、コンソールへ出す原因。UTF-8 の文字列

    if (!patrol_tool::LoadFile(PATROL_FILE_PATH, &toolRoutes, &message))
    {
        std::cout << "PatrolRouteLibrary: " << message << std::endl;
        return;
    }

    m_routes.reserve(toolRoutes.size());
    for (const patrol_tool::Route& toolRoute : toolRoutes)
    {
        m_routes.push_back(ConvertRoute(toolRoute));
    }
}

//----------------------------------------------------------------------------
//! 道はゲームの途中で変わらないため、何もしない
//----------------------------------------------------------------------------
void PatrolRouteLibrary::Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
}

//----------------------------------------------------------------------------
//! 道には見た目が無いため、何も描かない
//----------------------------------------------------------------------------
void PatrolRouteLibrary::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
}

//----------------------------------------------------------------------------
//! シーンから消えるときの後片付け
//----------------------------------------------------------------------------
void PatrolRouteLibrary::Dispose()
{
    // m_routes はデストラクターで破棄されるため、ここで解放するものはない
}

//----------------------------------------------------------------------------
//! 道の名前と点の数を、読み込んだ道ごとに表示する
//----------------------------------------------------------------------------
void PatrolRouteLibrary::DrawDebugUI()
{
    ImGui::SeparatorText("Patrol Routes");

    ImGui::Text("Routes: %zu", m_routes.size());
    for (const PatrolRoute& route : m_routes)
    {
        ImGui::BulletText("%s (%zu points)", route.m_name.c_str(), route.m_points.size());
    }
}

//----------------------------------------------------------------------------
//! 名前が一致する道の検索
//----------------------------------------------------------------------------
const PatrolRoute* PatrolRouteLibrary::FindRoute(const std::string& name) const
{
    for (const PatrolRoute& route : m_routes)
    {
        if (route.m_name == name)
        {
            return &route;
        }
    }

    return nullptr;
}
