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

public:
	static void SetCurrentScene(std::string);
	static void Dispose();
	static void Init();
	static void Update(uint64_t deltatime);
	static void Draw(uint64_t deltatime);
	// 今のシーンの、調整用の窓への表示。game.cpp で DebugUI に1回だけ登録する
	static void DrawDebugUI();
	static IScene* GetCurrentScene() { return m_scenes[m_currentSceneName].get(); }

};
