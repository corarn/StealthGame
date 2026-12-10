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
class TopViewCamera;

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
  void DrawTopViewSection();
  void DrawRouteListSection();
  void DrawRouteSection(patrol_tool::Route* route);
  void DrawPointListSection(patrol_tool::Route* route);
  void DrawPointSection(patrol_tool::Point* point);

  // 上から見る画面での、マウスとキーの操作。窓の上にマウスがあるときは、
  // 窓の操作を優先して何もしない。
  // - 左クリック: 点の上なら選んでドラッグで動かす。点の無い所なら、選んでいる
  //   道に点を足して、そのままドラッグで動かせるようにする
  // - 右ドラッグ: 画面を動かす。ホイール: マウスの下を中心に寄る・引く
  // - Delete キー: 選んでいる点を消す
  void HandleTopViewInput();

  // 上から見る画面で、点の番号と道の名前を、点の横に文字で出す。
  void DrawTopViewLabels();

  // 画面の screen_position から kPickRadiusPx 以内で一番近い点を探す。
  // 見つかったら true を返し、その道と点の番号を入れる。
  bool PickPoint(const Vector2& screen_position, const Vector2& screen_size,
                 int* route_index, int* point_index) const;

  void AddRoute();
  void DeleteSelectedRoute();
  void DeleteSelectedPoint();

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

  // Init で作り、シーンが持つ。PatrolEditor と同じときにシーンから消える。
  TopViewCamera* top_view_camera_ = nullptr;
  // 上から見る画面で、左ボタンを押したまま点を動かしている間 true。
  bool is_dragging_point_ = false;
};

#endif  // SRC_TOOLS_PATROL_EDITOR_H_
