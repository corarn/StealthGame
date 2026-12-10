#include "TopViewCamera.h"

#include <algorithm>
#include <iostream>

#include "../Application.h"
#include "../system/DebugUI.h"
#include "../system/renderer.h"

namespace {

// カメラを置く高さ（メートル）。ステージで一番高い物より上ならよい。
// 平行投影なので、高さを変えても映る大きさは変わらない。
constexpr float kEyeHeight = 100.0f;

// 地面より下をどこまで描くか（メートル）。床の板の厚み分が欠けないように。
constexpr float kBelowGroundDepth = 10.0f;

// 霧のためだけに送るカメラの高さ（メートル）。霧は 30m から濃くなるので、
// 10m にすると、画面の真ん中からおよそ 28m の範囲は霧がかからない。
constexpr float kFogEyeHeight = 10.0f;

// 線を描くジオメトリシェーダーは、SetLineWidth の太さを、遠近の割り算の
// 「前」の座標に足す。遠近のあるカメラでは、その太さが距離（w）で割られて
// 細くなるが、平行投影は w が 1 のままなので、太さが画面の 2.5% 分（0.05 の
// とき）にもなってしまう。そこで射影行列ぜんたいを kLineThinningScale 倍
// して w を大きくし、線だけを細くする（位置と奥行きは割り算で元に戻るので
// 変わらない）。
// 太さ 0.05 の線（道・視界の扇）が、画面の高さ 900px のとき約 3px になる値。
// 当たり判定の箱の枠（0.02）は約 1px になる。
constexpr float kLineThinningScale = 15.0f;

// 画面の上を +Z、右を +X にする。上から見た地図として読みやすい向き。
const Vector3 kScreenUpDirection = Vector3(0.0f, 0.0f, 1.0f);

}  // namespace

TopViewCamera::TopViewCamera(SceneBase* owning_scene)
    : GameObject(owning_scene) {}

void TopViewCamera::Init() {
  if (!environment_.Init()) {
    std::cout << "TopViewCamera: CEnvironmentCube の定数バッファを作れなかった"
              << std::endl;
  }
}

void TopViewCamera::Update(std::uint64_t /*delta_time_microsec*/) {}

void TopViewCamera::Draw(std::uint64_t /*delta_time_microsec*/) {
  if (!DebugUI::IsVisible() || !is_active_) return;

  const Vector3 eye(center_.x, kEyeHeight, center_.z);
  const Vector3 target(center_.x, 0.0f, center_.z);

  // 手前の切り口（near）を、カメラから「カメラの高さ − 切る高さ」の所に置く。
  // そこより上にある屋根などは、描かれずに切り取られる。
  Matrix4x4 view = DirectX::XMMatrixLookAtLH(eye, target, kScreenUpDirection);
  Matrix4x4 projection =
      DirectX::XMMatrixOrthographicLH(ViewWidth(), view_height_,
                                      kEyeHeight - cut_height_,
                                      kEyeHeight + kBelowGroundDepth) *
      kLineThinningScale;
  Renderer::SetViewMatrix(&view);
  Renderer::SetProjectionMatrix(&projection);

  fog_camera_.SetPosition(Vector3(center_.x, kFogEyeHeight, center_.z));
  fog_camera_.SetLookat(target);
  fog_camera_.SetUP(kScreenUpDirection);
  environment_.Update(fog_camera_);
  environment_.Bind();
}

void TopViewCamera::Dispose() {}

void TopViewCamera::set_view_height(float view_height) {
  view_height_ = std::clamp(view_height, kMinViewHeight, kMaxViewHeight);
}

void TopViewCamera::set_cut_height(float cut_height) {
  cut_height_ = std::clamp(cut_height, kMinCutHeight, kMaxCutHeight);
}

Vector3 TopViewCamera::ScreenToGround(const Vector2& screen_position,
                                      const Vector2& screen_size) const {
  // 画面の左端・右端を -1・+1、下端・上端を -1・+1 にした位置。
  const float normalized_x = screen_position.x / screen_size.x * 2.0f - 1.0f;
  const float normalized_y = 1.0f - screen_position.y / screen_size.y * 2.0f;
  return Vector3(center_.x + normalized_x * ViewWidth() * 0.5f, 0.0f,
                 center_.z + normalized_y * view_height_ * 0.5f);
}

Vector2 TopViewCamera::GroundToScreen(const Vector3& ground_position,
                                      const Vector2& screen_size) const {
  const float normalized_x =
      (ground_position.x - center_.x) / (ViewWidth() * 0.5f);
  const float normalized_y =
      (ground_position.z - center_.z) / (view_height_ * 0.5f);
  return Vector2((normalized_x + 1.0f) * 0.5f * screen_size.x,
                 (1.0f - normalized_y) * 0.5f * screen_size.y);
}

float TopViewCamera::ViewWidth() const {
  const float aspect_ratio = static_cast<float>(Application::GetWidth()) /
                             static_cast<float>(Application::GetHeight());
  return view_height_ * aspect_ratio;
}
