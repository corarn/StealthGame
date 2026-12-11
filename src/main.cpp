#include    "main.h"
#include    "Application.h"

// GPU が2つある PC で、速いほうの GPU で描くための印
// NVIDIA と AMD のドライバーは、exe にこの名前で 1 が入っていると、速いほうの GPU を選ぶ
// 名前と型は、ドライバーが探す形に合わせているため変えない
// Windows の設定でこの exe の GPU を選んである PC では、その設定が優先される
extern "C"
{
    __declspec(dllexport) DWORD NvOptimusEnablement                  = 1;
    __declspec(dllexport) int   AmdPowerXpressRequestHighPerformance = 1;
}

// エントリーポイント
int main(void)
{

#if defined(DEBUG) || defined(_DEBUG)
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#else
    HWND consoleWindow = GetConsoleWindow(); // コンソールウィンドウのハンドルを取得
    ShowWindow(consoleWindow, SW_HIDE);      // コンソールウィンドウを非表示にする
#endif//defined(DEBUG) || defined(_DEBUG)

    // アプリケーション実行
    Application app(SCREEN_WIDTH,SCREEN_HEIGHT);
    app.Run();

    return 0;
}