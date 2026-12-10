#include "PatrolEditor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <utility>

#include "../game/objects/Player.h"
#include "../system/DebugUI.h"
#include "../system/imgui/imgui.h"
#include "PatrolDrawer.h"
#include "ToolText.h"
#include "TopViewCamera.h"

namespace {

// 実行するときの作業フォルダ（プロジェクトのフォルダ）からの相対パス。
// stage.json と同じ場所に置く。
constexpr const char* kPatrolFilePath = "assets/level/patrols.json";

constexpr const char* kReloadPopupName = "ReloadConfirm";
constexpr const char* kDeleteRoutePopupName = "DeleteRouteConfirm";

// 名前の入力欄の大きさ（バイト）。日本語は1文字3バイトなので、日本語だけなら
// 21文字まで。
constexpr size_t kNameBufferSize = 64;

// 点の座標をドラッグで動かすときの、1ピクセルあたりのメートル。
constexpr float kPositionDragSpeed = 0.05f;

// 上から見る画面で、クリックした所から何ピクセル以内の点を「その点を押した」
// とみなすか。点の印（× の大きさ 0.3m）より少し広く、指で押しやすい大きさ。
constexpr float kPickRadiusPx = 12.0f;

// ホイール1目盛りで、映す広さを何倍にするか。1 より小さいので、ホイールを
// 前に回す（値が正）と寄る。
constexpr float kZoomStepRatio = 0.85f;

// 角度を -180〜180 度に収める。プレイヤーの rot.y は回り続けると 360 度を
// 超えるため。
float WrapDegrees(float degrees) {
  float wrapped = std::fmod(degrees + 180.0f, 360.0f);
  if (wrapped < 0.0f) wrapped += 360.0f;
  return wrapped - 180.0f;
}

}  // namespace

PatrolEditor::PatrolEditor(SceneBase* owning_scene)
    : GameObject(owning_scene) {}

void PatrolEditor::Init() {
  Load();
  // レイヤー 0 は、FollowCamera が先に入っている。後から入れた TopViewCamera
  // の Draw は FollowCamera より後に呼ばれるので、視点を上書きできる。
  top_view_camera_ = m_ownerscene->AddGameObject<TopViewCamera>(0);
}

void PatrolEditor::Update(std::uint64_t /*delta_time_microsec*/) {}

void PatrolEditor::Draw(std::uint64_t /*delta_time_microsec*/) {
  // 道の線は置くときの目安なので、遊ぶ人には見せない。
  if (!DebugUI::IsVisible()) return;
  patrol_tool::DrawRoutes(routes_, selected_route_index_,
                          selected_point_index_);
}

void PatrolEditor::Dispose() {}

void PatrolEditor::DrawDebugUI() {
  // SceneBase::DrawDebugUI は全員のつまみを "Tuning" の窓に並べるが、
  // エディターは項目が多いので自分の窓を出す。ImGui では、Begin と End の間で
  // 別の Begin を呼んでよい（中に入るのではなく、別の窓として出る）。
  ImGui::SetNextWindowPos(ImVec2(20.0f, 320.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(440.0f, 620.0f), ImGuiCond_FirstUseEver);
  if (ImGui::Begin("Patrol Editor")) {
    DrawFileSection();
    DrawTopViewSection();
    DrawRouteListSection();

    patrol_tool::Route* route = GetSelectedRoute();
    if (route != nullptr) {
      DrawRouteSection(route);
      DrawPointListSection(route);

      patrol_tool::Point* point = GetSelectedPoint();
      if (point != nullptr) DrawPointSection(point);
    }
  }
  ImGui::End();

  // マウスが窓の上にあるかは、全部の窓を出し終えてから判断する。
  if (top_view_camera_ != nullptr && top_view_camera_->is_active()) {
    HandleTopViewInput();
    DrawTopViewLabels();
  }
}

void PatrolEditor::DrawTopViewSection() {
  ImGui::SeparatorText(U8(u8"上から見る"));
  if (top_view_camera_ == nullptr) return;

  bool is_active = top_view_camera_->is_active();
  if (ImGui::Checkbox(U8(u8"上から見る画面にする"), &is_active)) {
    top_view_camera_->set_active(is_active);
    // 切りかえた直後に、自分がどこにいるかわかるように、プレイヤーを真ん中に
    // 映す。
    const Player* player = FindPlayer();
    if (is_active && player != nullptr) {
      top_view_camera_->set_center(player->getSRT().pos);
    }
  }
  if (!top_view_camera_->is_active()) return;

  float view_height = top_view_camera_->view_height();
  if (ImGui::SliderFloat(U8(u8"映す広さ (m)"), &view_height,
                         TopViewCamera::kMinViewHeight,
                         TopViewCamera::kMaxViewHeight, "%.0f",
                         ImGuiSliderFlags_Logarithmic)) {
    top_view_camera_->set_view_height(view_height);
  }

  float cut_height = top_view_camera_->cut_height();
  if (ImGui::SliderFloat(U8(u8"これより上は消す高さ (m)"), &cut_height,
                         TopViewCamera::kMinCutHeight,
                         TopViewCamera::kMaxCutHeight, "%.1f")) {
    top_view_camera_->set_cut_height(cut_height);
  }

  const Player* player = FindPlayer();
  ImGui::BeginDisabled(player == nullptr);
  if (ImGui::Button(U8(u8"プレイヤーを真ん中に映す"))) {
    top_view_camera_->set_center(player->getSRT().pos);
  }
  ImGui::EndDisabled();

  ImGui::TextDisabled(U8(u8"左クリック：点を足す／点をドラッグ：動かす"));
  ImGui::TextDisabled(
      U8(u8"右ドラッグ：画面を動かす／ホイール：寄る・引く／Delete：点を消す"));
  if (GetSelectedRoute() == nullptr) {
    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "%s",
                       U8(u8"道を選ぶと、クリックで点を足せます"));
  }
}

void PatrolEditor::HandleTopViewInput() {
  const ImGuiIO& io = ImGui::GetIO();
  if (!ImGui::IsMousePosValid()) return;  // マウスがゲームの画面の外にある

  const Vector2 screen_size(io.DisplaySize.x, io.DisplaySize.y);
  const Vector2 mouse(io.MousePos.x, io.MousePos.y);

  // 点を動かしている途中は、マウスが窓の上を通っても動かし続ける。
  if (is_dragging_point_) {
    patrol_tool::Point* point = GetSelectedPoint();
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || point == nullptr) {
      is_dragging_point_ = false;
    } else {
      const Vector3 ground = top_view_camera_->ScreenToGround(mouse, screen_size);
      if (point->pos.x != ground.x || point->pos.z != ground.z) {
        point->pos.x = ground.x;
        point->pos.z = ground.z;
        has_unsaved_changes_ = true;
      }
    }
  }

  // 入力欄に文字を打っている間の Delete は、文字を消すためのもの。
  if (!io.WantCaptureKeyboard && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
    DeleteSelectedPoint();
  }

  if (io.WantCaptureMouse) return;  // マウスが窓の上にある

  if (io.MouseWheel != 0.0f) {
    // マウスの下にある地面の位置が、寄ったあとも同じ所に映るように、真ん中を
    // ずらす。
    const Vector3 before = top_view_camera_->ScreenToGround(mouse, screen_size);
    top_view_camera_->set_view_height(top_view_camera_->view_height() *
                                      std::pow(kZoomStepRatio, io.MouseWheel));
    const Vector3 after = top_view_camera_->ScreenToGround(mouse, screen_size);
    top_view_camera_->set_center(top_view_camera_->center() + before - after);
  }

  if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
    // 画面の上は +Z なので、マウスを下へ動かすと（y が増えると）、地図を
    // 下へ引っぱった形になり、真ん中は +Z へずれる。
    const float meters_per_pixel =
        top_view_camera_->view_height() / screen_size.y;
    Vector3 center = top_view_camera_->center();
    center.x -= io.MouseDelta.x * meters_per_pixel;
    center.z += io.MouseDelta.y * meters_per_pixel;
    top_view_camera_->set_center(center);
  }

  if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
    int route_index = -1;
    int point_index = -1;
    if (PickPoint(mouse, screen_size, &route_index, &point_index)) {
      selected_route_index_ = route_index;
      selected_point_index_ = point_index;
      is_dragging_point_ = true;
    } else if (patrol_tool::Route* route = GetSelectedRoute()) {
      patrol_tool::Point point;
      point.pos = top_view_camera_->ScreenToGround(mouse, screen_size);
      InsertPointAfterSelection(route, point);
      is_dragging_point_ = true;
    }
  }
}

void PatrolEditor::DrawTopViewLabels() {
  const Vector2 screen_size(ImGui::GetIO().DisplaySize.x,
                            ImGui::GetIO().DisplaySize.y);
  // 背景の描画リストは、3D の画面より手前、ImGui の窓より奥に描かれる。
  ImDrawList* draw_list = ImGui::GetBackgroundDrawList();

  const ImU32 selected_color = IM_COL32(255, 255, 255, 255);
  const ImU32 other_color = IM_COL32(200, 160, 220, 200);
  // 点の印に文字が重ならないよう、右上にずらす。
  const ImVec2 label_offset(8.0f, -20.0f);

  for (int route_index = 0; route_index < static_cast<int>(routes_.size());
       ++route_index) {
    const patrol_tool::Route& route = routes_[route_index];
    const ImU32 color =
        route_index == selected_route_index_ ? selected_color : other_color;

    for (int point_index = 0;
         point_index < static_cast<int>(route.points.size()); ++point_index) {
      const Vector2 screen = top_view_camera_->GroundToScreen(
          route.points[point_index].pos, screen_size);
      const ImVec2 position(screen.x + label_offset.x,
                            screen.y + label_offset.y);

      // 最初の点には道の名前も付けて、どの道かわかるようにする。
      std::string label = std::to_string(point_index);
      if (point_index == 0) label = route.name + " " + label;
      draw_list->AddText(position, color, label.c_str());
    }
  }
}

bool PatrolEditor::PickPoint(const Vector2& screen_position,
                             const Vector2& screen_size, int* route_index,
                             int* point_index) const {
  float nearest_distance_squared = kPickRadiusPx * kPickRadiusPx;
  bool is_found = false;

  for (int r = 0; r < static_cast<int>(routes_.size()); ++r) {
    const std::vector<patrol_tool::Point>& points = routes_[r].points;
    for (int p = 0; p < static_cast<int>(points.size()); ++p) {
      const Vector2 screen =
          top_view_camera_->GroundToScreen(points[p].pos, screen_size);
      const float distance_squared =
          Vector2::DistanceSquared(screen, screen_position);
      // 同じ距離なら先に見つけた点にする（<= ではなく <）。
      if (distance_squared < nearest_distance_squared) {
        nearest_distance_squared = distance_squared;
        *route_index = r;
        *point_index = p;
        is_found = true;
      }
    }
  }
  return is_found;
}

void PatrolEditor::DrawFileSection() {
  ImGui::TextUnformatted(kPatrolFilePath);

  if (ImGui::Button(U8(u8"保存"))) Save();
  ImGui::SameLine();
  if (ImGui::Button(U8(u8"読み込み直す"))) {
    // 保存していない変更があるときだけ確かめる。押しまちがいで、置いた点が
    // まとめて消えないようにするため。
    if (has_unsaved_changes_) {
      ImGui::OpenPopup(kReloadPopupName);
    } else {
      Load();
    }
  }

  if (has_unsaved_changes_) {
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "%s",
                       U8(u8"＊保存していない変更あり"));
  }
  ImGui::TextWrapped("%s", status_message_.c_str());

  if (ImGui::BeginPopupModal(kReloadPopupName, nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::TextUnformatted(
        U8(u8"保存していない変更を捨てて、ファイルから読み込み直しますか？"));
    if (ImGui::Button(U8(u8"捨てて読み込む"))) {
      Load();
      ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(U8(u8"やめる"))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }
}

void PatrolEditor::DrawRouteListSection() {
  ImGui::SeparatorText(U8(u8"巡回の道"));

  if (routes_.empty()) {
    ImGui::TextUnformatted(U8(u8"（まだ1本もありません）"));
  }

  // 一覧は高さを決めた枠の中に出し、道が増えても下の項目が押し出されない
  // ようにする。
  const ImVec2 list_size(0.0f, ImGui::GetTextLineHeightWithSpacing() * 5.0f);
  if (ImGui::BeginChild("RouteList", list_size, ImGuiChildFlags_Border)) {
    for (int route_index = 0; route_index < static_cast<int>(routes_.size());
         ++route_index) {
      const patrol_tool::Route& route = routes_[route_index];

      ImGui::PushID(route_index);
      std::array<char, 160> label = {};
      std::snprintf(label.data(), label.size(), U8(u8"%s　（%s・点 %d 個）"),
                    route.name.c_str(), patrol_tool::ToString(route.loop),
                    static_cast<int>(route.points.size()));
      if (ImGui::Selectable(label.data(),
                            route_index == selected_route_index_) &&
          route_index != selected_route_index_) {
        selected_route_index_ = route_index;
        selected_point_index_ = -1;
      }
      ImGui::PopID();
    }
  }
  ImGui::EndChild();

  if (ImGui::Button(U8(u8"道を足す"))) AddRoute();

  ImGui::SameLine();
  ImGui::BeginDisabled(GetSelectedRoute() == nullptr);
  if (ImGui::Button(U8(u8"選んだ道を消す"))) {
    ImGui::OpenPopup(kDeleteRoutePopupName);
  }
  ImGui::EndDisabled();

  if (ImGui::BeginPopupModal(kDeleteRoutePopupName, nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize)) {
    const patrol_tool::Route* route = GetSelectedRoute();
    if (route != nullptr) {
      ImGui::Text(U8(u8"道「%s」（点 %d 個）を消しますか？"),
                  route->name.c_str(), static_cast<int>(route->points.size()));
    }
    if (ImGui::Button(U8(u8"消す"))) {
      DeleteSelectedRoute();
      ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(U8(u8"やめる"))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }
}

void PatrolEditor::DrawRouteSection(patrol_tool::Route* route) {
  ImGui::SeparatorText(U8(u8"選んだ道"));

  // ImGui の入力欄は char の配列に書くので、毎フレーム名前を写してから渡し、
  // 変わったときだけ戻す。
  std::array<char, kNameBufferSize> name_buffer = {};
  route->name.copy(name_buffer.data(), name_buffer.size() - 1);
  if (ImGui::InputText(U8(u8"名前"), name_buffer.data(), name_buffer.size())) {
    route->name = name_buffer.data();
    has_unsaved_changes_ = true;
  }

  ImGui::TextUnformatted(U8(u8"最後の点に着いたら："));
  if (ImGui::RadioButton(U8(u8"cycle（最初の点へ戻って回る）"),
                         route->loop == patrol_tool::LoopMode::kCycle)) {
    route->loop = patrol_tool::LoopMode::kCycle;
    has_unsaved_changes_ = true;
  }
  if (ImGui::RadioButton(U8(u8"pingpong（来た道を戻る）"),
                         route->loop == patrol_tool::LoopMode::kPingPong)) {
    route->loop = patrol_tool::LoopMode::kPingPong;
    has_unsaved_changes_ = true;
  }
}

void PatrolEditor::DrawPointListSection(patrol_tool::Route* route) {
  ImGui::SeparatorText(U8(u8"点"));

  const ImVec2 list_size(0.0f, ImGui::GetTextLineHeightWithSpacing() * 6.0f);
  if (ImGui::BeginChild("PointList", list_size, ImGuiChildFlags_Border)) {
    for (int point_index = 0;
         point_index < static_cast<int>(route->points.size()); ++point_index) {
      const patrol_tool::Point& point = route->points[point_index];

      ImGui::PushID(point_index);
      std::array<char, 160> label = {};
      if (point.has_look_yaw) {
        std::snprintf(label.data(), label.size(),
                      U8(u8"%d　(%.2f, %.2f, %.2f)　待つ %.1f 秒・%.0f 度を向く"),
                      point_index, point.pos.x, point.pos.y, point.pos.z,
                      point.wait_sec, point.look_yaw_deg);
      } else {
        std::snprintf(label.data(), label.size(),
                      U8(u8"%d　(%.2f, %.2f, %.2f)　待つ %.1f 秒"), point_index,
                      point.pos.x, point.pos.y, point.pos.z, point.wait_sec);
      }
      if (ImGui::Selectable(label.data(),
                            point_index == selected_point_index_)) {
        selected_point_index_ = point_index;
      }
      ImGui::PopID();
    }
  }
  ImGui::EndChild();

  const Player* player = FindPlayer();

  ImGui::BeginDisabled(player == nullptr);
  if (ImGui::Button(U8(u8"プレイヤーの位置に点を足す"))) {
    patrol_tool::Point point;
    point.pos = player->getSRT().pos;
    InsertPointAfterSelection(route, point);
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::TextDisabled(U8(u8"（選んだ点の次に入る）"));

  const bool has_selected_point = GetSelectedPoint() != nullptr;

  ImGui::BeginDisabled(!has_selected_point);
  if (ImGui::Button(U8(u8"選んだ点を消す"))) DeleteSelectedPoint();

  ImGui::SameLine();
  ImGui::BeginDisabled(selected_point_index_ <= 0);
  if (ImGui::ArrowButton("MoveUp", ImGuiDir_Up)) {
    std::swap(route->points[selected_point_index_],
              route->points[selected_point_index_ - 1]);
    --selected_point_index_;
    has_unsaved_changes_ = true;
  }
  ImGui::EndDisabled();

  ImGui::SameLine();
  // 点の数は、すぐ上の「消す」で同じフレームのうちに減ることがあるので、
  // ここで数え直す。
  const int last_index = static_cast<int>(route->points.size()) - 1;
  ImGui::BeginDisabled(selected_point_index_ < 0 ||
                       selected_point_index_ >= last_index);
  if (ImGui::ArrowButton("MoveDown", ImGuiDir_Down)) {
    std::swap(route->points[selected_point_index_],
              route->points[selected_point_index_ + 1]);
    ++selected_point_index_;
    has_unsaved_changes_ = true;
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::TextDisabled(U8(u8"（順番を入れかえる）"));
  ImGui::EndDisabled();
}

void PatrolEditor::DrawPointSection(patrol_tool::Point* point) {
  ImGui::SeparatorText(U8(u8"選んだ点"));

  if (ImGui::DragFloat3(U8(u8"位置 (m)"), &point->pos.x, kPositionDragSpeed,
                        0.0f, 0.0f, "%.2f")) {
    has_unsaved_changes_ = true;
  }

  const Player* player = FindPlayer();

  ImGui::BeginDisabled(player == nullptr);
  if (ImGui::Button(U8(u8"プレイヤーの位置へ動かす"))) {
    point->pos = player->getSRT().pos;
    has_unsaved_changes_ = true;
  }
  ImGui::EndDisabled();

  if (ImGui::DragFloat(U8(u8"待つ秒数 waitSec"), &point->wait_sec, 0.05f, 0.0f,
                       60.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp)) {
    has_unsaved_changes_ = true;
  }

  if (ImGui::Checkbox(U8(u8"待つ間に向く角度を決める"),
                      &point->has_look_yaw)) {
    has_unsaved_changes_ = true;
  }
  if (!point->has_look_yaw) {
    ImGui::TextDisabled(U8(u8"（決めないときは、次の点を向く）"));
    return;
  }

  if (ImGui::SliderFloat(U8(u8"lookYawDeg (度)"), &point->look_yaw_deg,
                         -180.0f, 180.0f, "%.1f",
                         ImGuiSliderFlags_AlwaysClamp)) {
    has_unsaved_changes_ = true;
  }
  ImGui::TextDisabled(U8(u8"（0 が +Z、90 が +X、-90 が -X、180 が -Z）"));

  ImGui::BeginDisabled(player == nullptr);
  if (ImGui::Button(U8(u8"今のプレイヤーの向きにする"))) {
    point->look_yaw_deg =
        WrapDegrees(DirectX::XMConvertToDegrees(player->getSRT().rot.y));
    has_unsaved_changes_ = true;
  }
  ImGui::EndDisabled();
}

void PatrolEditor::AddRoute() {
  // ほかの道と重ならない名前を付ける。名前はあとで入力欄から変えられる。
  int number = static_cast<int>(routes_.size()) + 1;
  std::string name;
  while (true) {
    name = "Patrol_" + std::to_string(number);
    const bool is_used =
        std::any_of(routes_.begin(), routes_.end(),
                    [&name](const patrol_tool::Route& route) {
                      return route.name == name;
                    });
    if (!is_used) break;
    ++number;
  }

  patrol_tool::Route route;
  route.name = name;
  routes_.push_back(route);

  selected_route_index_ = static_cast<int>(routes_.size()) - 1;
  selected_point_index_ = -1;
  has_unsaved_changes_ = true;
}

void PatrolEditor::DeleteSelectedRoute() {
  if (GetSelectedRoute() == nullptr) return;

  routes_.erase(routes_.begin() + selected_route_index_);
  selected_route_index_ =
      std::min(selected_route_index_, static_cast<int>(routes_.size()) - 1);
  selected_point_index_ = -1;
  has_unsaved_changes_ = true;
}

void PatrolEditor::DeleteSelectedPoint() {
  patrol_tool::Route* route = GetSelectedRoute();
  if (GetSelectedPoint() == nullptr) return;

  route->points.erase(route->points.begin() + selected_point_index_);
  // 続けて消せるよう、次の点（最後の点を消したときは1つ前の点）を選ぶ。
  selected_point_index_ = std::min(selected_point_index_,
                                   static_cast<int>(route->points.size()) - 1);
  is_dragging_point_ = false;
  has_unsaved_changes_ = true;
}

void PatrolEditor::InsertPointAfterSelection(patrol_tool::Route* route,
                                             const patrol_tool::Point& point) {
  const int point_count = static_cast<int>(route->points.size());
  const bool has_selected_point =
      selected_point_index_ >= 0 && selected_point_index_ < point_count;
  const int insert_index =
      has_selected_point ? selected_point_index_ + 1 : point_count;

  route->points.insert(route->points.begin() + insert_index, point);
  selected_point_index_ = insert_index;
  has_unsaved_changes_ = true;
}

patrol_tool::Route* PatrolEditor::GetSelectedRoute() {
  if (selected_route_index_ < 0 ||
      selected_route_index_ >= static_cast<int>(routes_.size())) {
    return nullptr;
  }
  return &routes_[selected_route_index_];
}

patrol_tool::Point* PatrolEditor::GetSelectedPoint() {
  patrol_tool::Route* route = GetSelectedRoute();
  if (route == nullptr || selected_point_index_ < 0 ||
      selected_point_index_ >= static_cast<int>(route->points.size())) {
    return nullptr;
  }
  return &route->points[selected_point_index_];
}

void PatrolEditor::ClampSelection() {
  if (selected_route_index_ >= static_cast<int>(routes_.size())) {
    selected_route_index_ = static_cast<int>(routes_.size()) - 1;
  }

  const patrol_tool::Route* route = GetSelectedRoute();
  if (route == nullptr ||
      selected_point_index_ >= static_cast<int>(route->points.size())) {
    selected_point_index_ = -1;
  }
}

Player* PatrolEditor::FindPlayer() const {
  return m_ownerscene->GetGameObject<Player>();
}

void PatrolEditor::Load() {
  // 読み込みに失敗したときは routes_ が元のままなので、変更ありの印も残す。
  if (patrol_tool::LoadFile(kPatrolFilePath, &routes_, &status_message_)) {
    has_unsaved_changes_ = false;
  }
  ClampSelection();
}

void PatrolEditor::Save() {
  if (patrol_tool::SaveFile(kPatrolFilePath, routes_, &status_message_)) {
    has_unsaved_changes_ = false;
  }
}
