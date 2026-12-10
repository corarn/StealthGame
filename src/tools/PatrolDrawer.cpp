#include "PatrolDrawer.h"

#include <cmath>
#include <cstddef>

#include "../system/LineDrawer.h"
#include "../system/renderer.h"

namespace patrol_tool {
namespace {

// 敵の視界の扇（0.05）と同じ太さ。当たり判定の箱の枠（0.02）より太くして、
// 道を見分けやすくする。
constexpr float kLineWidth = 0.05f;

// 床と同じ高さに描くと床の模様とちらつくので、少し浮かせる。
constexpr float kLiftHeight = 0.05f;

// 点に立てる縦の棒の高さ。遠くからでも点の場所がわかるように。
constexpr float kPointPostHeight = 1.0f;
constexpr float kPointCrossHalfSize = 0.3f;  // 点の足元の × の大きさ
constexpr float kArrowHeadLength = 0.5f;     // 進む向きの矢じりの長さ
constexpr float kArrowHeadAngleRad = 0.5f;   // 矢じりの開き（約 30 度）
constexpr float kLookArrowLength = 1.5f;     // 向く角度を示す矢印の長さ

// 色は、ほかの線（箱の枠の水色・灰色、視界の扇の黄・オレンジ・赤）と
// 見分けられるものにする。
const Color kSelectedRouteColor = Color(1.0f, 0.3f, 1.0f, 1.0f);  // 明るい紫
const Color kOtherRouteColor = Color(0.5f, 0.2f, 0.6f, 1.0f);     // 暗い紫
// 最初の点は緑。どこから歩き出すかがわかるように。
const Color kStartPointColor = Color(0.2f, 1.0f, 0.3f, 1.0f);
const Color kSelectedPointColor = Color(1.0f, 1.0f, 1.0f, 1.0f);  // 白
const Color kLookArrowColor = Color(0.4f, 0.8f, 1.0f, 1.0f);      // 明るい青

void DrawLine(const Vector3& from, const Vector3& to, const Color& color) {
  const Vector3 difference = to - from;
  const float length = difference.Length();
  if (length < 0.0001f) return;
  LineDrawerDraw(length, from, difference / length, color);
}

Vector3 Lift(const Vector3& position) {
  return position + Vector3(0.0f, kLiftHeight, 0.0f);
}

// y 軸まわりに yaw_rad 回した前の向き。0 が +Z、+90 度が +X
// （キャラクターの rot.y と同じ決まり）。
Vector3 YawToDirection(float yaw_rad) {
  return Vector3(std::sin(yaw_rad), 0.0f, std::cos(yaw_rad));
}

// from から to へ向かう線と、その真ん中に進む向きの矢じりを描く。
void DrawSegmentWithArrow(const Vector3& from, const Vector3& to,
                          const Color& color) {
  DrawLine(from, to, color);

  Vector3 forward = to - from;
  forward.y = 0.0f;
  // 短い線に矢じりを付けると、線より矢じりのほうが目立つため付けない。
  if (forward.Length() < kArrowHeadLength * 2.0f) return;

  const float forward_yaw_rad = std::atan2(forward.x, forward.z);
  const Vector3 middle = (from + to) * 0.5f;
  const Vector3 left_back =
      -YawToDirection(forward_yaw_rad - kArrowHeadAngleRad) * kArrowHeadLength;
  const Vector3 right_back =
      -YawToDirection(forward_yaw_rad + kArrowHeadAngleRad) * kArrowHeadLength;
  DrawLine(middle, middle + left_back, color);
  DrawLine(middle, middle + right_back, color);
}

void DrawPointMarker(const Point& point, const Color& color) {
  const Vector3 base = Lift(point.pos);
  const float half = kPointCrossHalfSize;
  DrawLine(base, base + Vector3(0.0f, kPointPostHeight, 0.0f), color);
  DrawLine(base + Vector3(-half, 0.0f, -half), base + Vector3(half, 0.0f, half),
           color);
  DrawLine(base + Vector3(-half, 0.0f, half), base + Vector3(half, 0.0f, -half),
           color);

  if (point.has_look_yaw) {
    const float yaw_rad = DirectX::XMConvertToRadians(point.look_yaw_deg);
    const Vector3 tip = base + YawToDirection(yaw_rad) * kLookArrowLength;
    DrawLine(base, tip, kLookArrowColor);
    DrawLine(tip,
             tip - YawToDirection(yaw_rad - kArrowHeadAngleRad) *
                       kArrowHeadLength,
             kLookArrowColor);
    DrawLine(tip,
             tip - YawToDirection(yaw_rad + kArrowHeadAngleRad) *
                       kArrowHeadLength,
             kLookArrowColor);
  }
}

void DrawRoute(const Route& route, bool is_selected_route,
               int selected_point_index) {
  const Color route_color =
      is_selected_route ? kSelectedRouteColor : kOtherRouteColor;
  const size_t point_count = route.points.size();

  for (size_t i = 0; i + 1 < point_count; ++i) {
    DrawSegmentWithArrow(Lift(route.points[i].pos),
                         Lift(route.points[i + 1].pos), route_color);
  }

  // cycle は最後の点から最初の点へ戻るので、その線も描く。pingpong は
  // 来た道を戻るだけなので描かない。
  if (route.loop == LoopMode::kCycle && point_count >= 3) {
    DrawSegmentWithArrow(Lift(route.points[point_count - 1].pos),
                         Lift(route.points[0].pos), route_color);
  }

  for (size_t i = 0; i < point_count; ++i) {
    Color marker_color = route_color;
    if (i == 0) marker_color = kStartPointColor;
    if (is_selected_route && static_cast<int>(i) == selected_point_index) {
      marker_color = kSelectedPointColor;
    }
    DrawPointMarker(route.points[i], marker_color);
  }
}

}  // namespace

void DrawRoutes(const std::vector<Route>& routes, int selected_route_index,
                int selected_point_index) {
  // 線の太さは、ほかの線の描画で変えられている場合があるため、描くたびに
  // 設定する。
  SetLineWidth(kLineWidth);
  Renderer::SetDepthEnable(false);

  // 選んでいる道を最後に描き、ほかの道と重なったときに上に見えるようにする。
  const int route_count = static_cast<int>(routes.size());
  for (int route_index = 0; route_index < route_count; ++route_index) {
    if (route_index == selected_route_index) continue;
    DrawRoute(routes[route_index], /*is_selected_route=*/false, -1);
  }
  if (selected_route_index >= 0 && selected_route_index < route_count) {
    DrawRoute(routes[selected_route_index], /*is_selected_route=*/true,
              selected_point_index);
  }

  Renderer::SetDepthEnable(true);
}

}  // namespace patrol_tool
