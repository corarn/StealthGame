#include "PatrolEditor.h"

#include "../system/imgui/imgui.h"
#include "ToolText.h"

namespace {

// 実行するときの作業フォルダ（プロジェクトのフォルダ）からの相対パス。
// stage.json と同じ場所に置く。
constexpr const char* kPatrolFilePath = "assets/level/patrols.json";

}  // namespace

PatrolEditor::PatrolEditor(SceneBase* owning_scene)
    : GameObject(owning_scene) {}

void PatrolEditor::Init() { Load(); }

void PatrolEditor::Update(std::uint64_t /*delta_time_microsec*/) {}

void PatrolEditor::Draw(std::uint64_t /*delta_time_microsec*/) {}

void PatrolEditor::Dispose() {}

void PatrolEditor::DrawDebugUI() {
  // SceneBase::DrawDebugUI は全員のつまみを "Tuning" の窓に並べるが、
  // エディターは項目が多いので自分の窓を出す。ImGui では、Begin と End の間で
  // 別の Begin を呼んでよい（中に入るのではなく、別の窓として出る）。
  ImGui::SetNextWindowPos(ImVec2(20.0f, 320.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(440.0f, 520.0f), ImGuiCond_FirstUseEver);
  if (ImGui::Begin("Patrol Editor")) {
    ImGui::TextUnformatted(kPatrolFilePath);
    if (ImGui::Button(U8(u8"保存"))) Save();
    ImGui::SameLine();
    if (ImGui::Button(U8(u8"読み込み直す"))) Load();
    ImGui::TextWrapped("%s", status_message_.c_str());

    ImGui::SeparatorText(U8(u8"巡回の道"));
    if (routes_.empty()) {
      ImGui::TextUnformatted(U8(u8"（まだ1本もありません）"));
    }
    for (const patrol_tool::Route& route : routes_) {
      ImGui::BulletText(U8(u8"%s　%s　点 %d 個"), route.name.c_str(),
                        patrol_tool::ToString(route.loop),
                        static_cast<int>(route.points.size()));
    }
  }
  ImGui::End();
}

void PatrolEditor::Load() {
  patrol_tool::LoadFile(kPatrolFilePath, &routes_, &status_message_);
}

void PatrolEditor::Save() {
  patrol_tool::SaveFile(kPatrolFilePath, routes_, &status_message_);
}
