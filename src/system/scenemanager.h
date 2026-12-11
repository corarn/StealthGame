#pragma once
#include <memory>
#include <unordered_map>
#include <string>
#include <cstdint>
#include "IScene.h"
#include "noncopyable.h"

// 前方宣言
class IScene;

class SceneManager : NonCopyable{

	static inline std::unordered_map<std::string, std::unique_ptr<IScene>> m_scenes{};
	static inline std::string m_currentSceneName{};
	// 次の Update の最初に切り替えるシーンの名前。空のときは予約なし
	static inline std::string m_pendingSceneName{};
	// m_pendingSceneName と一緒に予約された、次のシーンへ渡す文字列
	static inline std::string m_pendingSceneOptions{};
	static inline std::string m_currentSceneOptions{};

	// 予約されたシーンへ切り替える。古いシーンの Dispose は、新しいシーンの Init より先に呼ぶ
	static void ApplyPendingSceneChange();

public:
	// 起動したときの最初のシーンを、その場で作る。シーンの Update の中では呼ばない（実行中のシーンを消すため）
	static void SetCurrentScene(std::string);
	// 遊んでいる途中にシーンを変える。呼んだシーンの Update が終わるまで消さないよう、次の Update の最初まで待つ
	// sceneOptions は、次のシーンが GetCurrentSceneOptions で読む文字列。SceneManager は中身の意味を見ない
	// sceneOptions の既定値を空にしたのは、Unreal Engine の OpenLevel の Options と同じ形にするため
	static void RequestSceneChange(const std::string& sceneName, const std::string& sceneOptions = "");
	// 今のシーンを作るときに RequestSceneChange で渡された文字列。起動したときの最初のシーンと、渡されなかったときは空
	static const std::string& GetCurrentSceneOptions();
	static void Dispose();
	static void Init();
	static void Update(uint64_t deltatime);
	static void Draw(uint64_t deltatime);
	// 今のシーンの、調整用の窓への表示。game.cpp で DebugUI に1回だけ登録する
	static void DrawDebugUI();
	static IScene* GetCurrentScene() { return m_scenes[m_currentSceneName].get(); }

};
