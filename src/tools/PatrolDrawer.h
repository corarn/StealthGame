// 巡回の道を、3D の画面に線と印で描く。PatrolEditor が F1 の窓を出している
// 間だけ呼ぶ。

#ifndef SRC_TOOLS_PATROL_DRAWER_H_
#define SRC_TOOLS_PATROL_DRAWER_H_

#include <vector>

#include "PatrolFile.h"

namespace patrol_tool {

// routes を全部描く。selected_route_index の道は明るい色で、
// selected_point_index の点は白で描く（-1 は選んでいない）。
// 壁の向こうの道も見えるよう、奥行きの判定を切って描く（描き終えたら元に戻す）。
void DrawRoutes(const std::vector<Route>& routes, int selected_route_index,
                int selected_point_index);

}  // namespace patrol_tool

#endif  // SRC_TOOLS_PATROL_DRAWER_H_
