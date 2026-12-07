#pragma once

#include <d3d11.h>
#include <vector>
#include <functional>
#include "../Application.h"

#include "imGui/imgui.h"
#include "imgui/imgui_impl_dx11.h"
#include "imgui/imgui_impl_win32.h"

class DebugUI {
    static std::vector<std::function<void(void)>> m_debugfunction;
    // 調整用の窓を出しているか。F1 で切り替える。書き換えるのは DebugUI::Update だけ（外からは IsVisible で読むだけ）
    static bool m_isVisible;
public:

    static void Init(ID3D11Device* device, ID3D11DeviceContext* context);

    // デバッグ表示関数の登録
    static void RedistDebugFunction(std::function<void(void)> f);

    // F1 で窓のオン・オフを切り替える。シーンの Update より先に呼ぶ
    static void Update();

    // 窓を出しているか。出している間は、マウスを窓の操作に使う
    static bool IsVisible();

    static void Render();

    static void DisposeUI();
};

