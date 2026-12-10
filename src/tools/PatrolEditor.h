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

class Player;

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

  // 窓の中の区切りごとに分けたもの。上から順に呼ぶ。
  void DrawFileSection();
  void DrawRouteListSection();
  void DrawRouteSection(patrol_tool::Route* route);
  void DrawPointListSection(patrol_tool::Route* route);
  void DrawPointSection(patrol_tool::Point* point);

  void AddRoute();
  void DeleteSelectedRoute();

  // 選んでいる点の後ろに新しい点を入れる。何も選んでいないときは最後に足す。
  // 入れた点を選ぶ。
  void InsertPointAfterSelection(patrol_tool::Route* route,
                                 const patrol_tool::Point& point);

  patrol_tool::Route* GetSelectedRoute();
  patrol_tool::Point* GetSelectedPoint();

  // 道の数・点の数が変わったあとに、選んでいる番号が範囲の外を指さないように
  // 直す。
  void ClampSelection();

  Player* FindPlayer() const;

  std::vector<patrol_tool::Route> routes_;
  int selected_route_index_ = -1;  // -1 は何も選んでいない
  // selected_route_index_ の道の中の番号。-1 は何も選んでいない。
  int selected_point_index_ = -1;
  bool has_unsaved_changes_ = false;
  // 最後に読み込み・保存したときの結果。窓に出す（UTF-8）。
  std::string status_message_;
};

#endif  // SRC_TOOLS_PATROL_EDITOR_H_
