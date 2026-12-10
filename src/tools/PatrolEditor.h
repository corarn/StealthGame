// 敵の巡回の道を、ゲームの中で置く・直すエディター。
//
// F1 の調整用の窓が出ている間だけ動き、"Patrol Editor" という自分の窓を出す。
// 道は assets/level/patrols.json に保存する。stage.json とは分けている
// （stage.json はステージを作り直すたびに上書きされるため）。
// GameScene の Init の最後で、レイヤー 3 に1つだけ作る。

#ifndef SRC_TOOLS_PATROL_EDITOR_H_
#define SRC_TOOLS_PATROL_EDITOR_H_

#include <cstdint>
#include <string>
#include <vector>

#include "../gameobject/gameobject.h"
#include "PatrolFile.h"

class PatrolEditor : public GameObject {
 public:
  explicit PatrolEditor(SceneBase* owning_scene);

  void Init() override;
  void Update(std::uint64_t delta_time_microsec) override;
  void Draw(std::uint64_t delta_time_microsec) override;
  void Dispose() override;
  void DrawDebugUI() override;

 private:
  void Load();
  void Save();

  std::vector<patrol_tool::Route> routes_;
  // 最後に読み込み・保存したときの結果。窓に出す（UTF-8）。
  std::string status_message_;
};

#endif  // SRC_TOOLS_PATROL_EDITOR_H_
