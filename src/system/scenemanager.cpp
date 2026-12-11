#include	"scenemanager.h"
#include	"SceneClassFactory.h"

// 登録されているシーンを全て破棄する
void SceneManager::Dispose() 
{
	// 登録されているすべてシーンの終了処理
	for (auto& s : m_scenes) 
	{
		s.second->Dispose();
	}

	m_scenes.clear();
	m_currentSceneName.clear();
}

void SceneManager::SetCurrentScene(std::string currentscenename) 
{
	m_currentSceneName = currentscenename;
	auto obj = SceneClassFactory::getInstance().create(currentscenename);
	obj->Init();
	m_scenes[m_currentSceneName] = std::move(obj);
}

void SceneManager::RequestSceneChange(const std::string& sceneName, const std::string& sceneOptions)
{
	m_pendingSceneName = sceneName;
	m_pendingSceneOptions = sceneOptions;
}

const std::string& SceneManager::GetCurrentSceneOptions()
{
	return m_currentSceneOptions;
}

void SceneManager::ApplyPendingSceneChange()
{
	if (m_pendingSceneName.empty())
	{
		return;
	}

	m_scenes[m_currentSceneName]->Dispose();
	m_scenes.erase(m_currentSceneName);

	// 予約を消してから作る。新しいシーンの Init の中でまた予約されたとき、その予約を消さないため
	const std::string nextSceneName = m_pendingSceneName;
	m_pendingSceneName.clear();
	// 新しいシーンの Init で読めるよう、SetCurrentScene より前に置き換える
	m_currentSceneOptions = m_pendingSceneOptions;
	m_pendingSceneOptions.clear();
	SetCurrentScene(nextSceneName);
}

void SceneManager::Init()
{
}

void SceneManager::Draw(uint64_t deltatime)
{

	// 現在のシーンを描画
	m_scenes[m_currentSceneName]->Draw(deltatime);
}

// 今のシーンの、調整用の窓への表示
void SceneManager::DrawDebugUI()
{
	m_scenes[m_currentSceneName]->DrawDebugUI();
}

void SceneManager::Update(uint64_t deltatime)
{
	ApplyPendingSceneChange();

	// 現在のシーンを更新
	m_scenes[m_currentSceneName]->Update(deltatime);
}