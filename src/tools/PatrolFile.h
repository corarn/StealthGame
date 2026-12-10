// 巡回の道のデータと、assets/level/patrols.json の読み書き。
// 今は PatrolEditor だけが使う。
//
// ファイルの形:
// {
//   "version": 1,
//   "patrols": [
//     { "name": "Yard_A", "loop": "cycle",
//       "points": [
//         { "pos": [-36.0, 0.0, -23.0], "waitSec": 2.0, "lookYawDeg": 180.0 },
//         { "pos": [-29.0, 0.0, -23.0], "waitSec": 1.5 }
//       ] }
//   ]
// }

#ifndef SRC_TOOLS_PATROL_FILE_H_
#define SRC_TOOLS_PATROL_FILE_H_

#include <string>
#include <vector>

#include "../system/commontypes.h"

namespace patrol_tool {

// 最後の点に着いたあと、どう続けるか。
enum class LoopMode {
  kCycle,     // "cycle": 最後の点から最初の点へ戻り、同じ向きに回り続ける
  kPingPong,  // "pingpong": 最後の点で折り返し、来た道を逆にたどる
};

struct Point {
  Vector3 pos = Vector3(0.0f, 0.0f, 0.0f);  // メートル。y は床の高さ
  float wait_sec = 0.0f;  // この点で立ち止まる秒数
  // false のときは look_yaw_deg をファイルに書かない（敵は次の点を向く）。
  bool has_look_yaw = false;
  // 立ち止まっている間に向く角度（度）。0 が +Z、90 が +X
  // （キャラクターの rot.y と同じ決まり）。
  float look_yaw_deg = 0.0f;
};

struct Route {
  std::string name;
  LoopMode loop = LoopMode::kCycle;
  std::vector<Point> points;
};

// "cycle" か "pingpong" を返す。
const char* ToString(LoopMode loop);

// path のファイルを読んで routes に入れる。message には窓に出す説明（UTF-8）
// を入れる。
// - ファイルが無いとき: routes を空にして true を返す（巡回の道はゼロから置く
//   ので、無いのは正常）。
// - 書き方がおかしいとき: routes には触らずに false を返す（編集中の道を
//   消さないため）。
bool LoadFile(const std::string& path, std::vector<Route>* routes,
              std::string* message);

// routes を path のファイルに書く。message には窓に出す説明（UTF-8）を入れる。
// 数は小数2けた（1cm・0.01秒・0.01度）に丸める。float のまま書くと -36.2 が
// -36.20000076 のようになり、人が読みにくいため。
// 書いている途中で失敗しても元のファイルが壊れないよう、一時ファイルに書いて
// から置き換える。
bool SaveFile(const std::string& path, const std::vector<Route>& routes,
              std::string* message);

}  // namespace patrol_tool

#endif  // SRC_TOOLS_PATROL_FILE_H_
