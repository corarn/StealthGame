// ステージを真上から見下ろすカメラ。巡回の道を地図のように置くために使う。
//
// PatrolEditor が Init で、レイヤー 0 に1つだけ作る。レイヤー 0 の中で
// FollowCamera より後に Draw が呼ばれ、FollowCamera が送った視点を上書きする。
// F1 の窓が出ていて、set_active(true) のときだけ働く。
//
// 平行投影（遠くの物も同じ大きさに見える）にしているので、画面の1ピクセルが
// どこでも同じ長さになり、マウスの位置を地面の座標へそのまま直せる。

#ifndef SRC_TOOLS_TOP_VIEW_CAMERA_H_
#define SRC_TOOLS_TOP_VIEW_CAMERA_H_

#include <cstdint>

#include "../gameobject/gameobject.h"
#include "../system/CEnvironmentCube.h"
#include "../system/camera.h"

class TopViewCamera : public GameObject {
 public:
  explicit TopViewCamera(SceneBase* owning_scene);

  void Init() override;
  void Update(std::uint64_t delta_time_microsec) override;
  void Draw(std::uint64_t delta_time_microsec) override;
  void Dispose() override;

  bool is_active() const { return is_active_; }
  void set_active(bool is_active) { is_active_ = is_active; }

  // 画面の真ん中に映す地面の位置（y は使わない）。
  Vector3 center() const { return center_; }
  void set_center(const Vector3& center) { center_ = center; }

  // 画面の縦に映す長さ（メートル）。小さいほど寄って見える。
  float view_height() const { return view_height_; }
  void set_view_height(float view_height);

  // この高さ（メートル）より上は描かない。屋根や看板を消して、床を見るため。
  float cut_height() const { return cut_height_; }
  void set_cut_height(float cut_height);

  // 画面の上の位置（ピクセル）を、高さ 0 の地面の位置に直す。
  // screen_size は画面全体の大きさ（ピクセル）。
  // 例: 画面の真ん中 → center() と同じ x・z
  Vector3 ScreenToGround(const Vector2& screen_position,
                         const Vector2& screen_size) const;

  // ScreenToGround の逆。地面の位置が画面のどこに映るか（ピクセル）。
  Vector2 GroundToScreen(const Vector3& ground_position,
                         const Vector2& screen_size) const;

  // 寄れる・引ける限りと、切る高さの限り（メートル）。
  static constexpr float kMinViewHeight = 5.0f;
  static constexpr float kMaxViewHeight = 300.0f;
  static constexpr float kMinCutHeight = 0.5f;
  static constexpr float kMaxCutHeight = 30.0f;

 private:
  float ViewWidth() const;

  bool is_active_ = false;
  Vector3 center_ = Vector3(0.0f, 0.0f, 0.0f);
  float view_height_ = 60.0f;  // ステージ（約 90m × 70m）の一部が映る広さ
  // 壁（約 2〜3m）は残し、倉庫の屋根は消える高さ。
  float cut_height_ = 2.5f;

  // PBR のシェーダーは、霧の濃さをカメラからの距離で決める（30m から濃く
  // なる）。真上の高い所のカメラの位置を送ると全部が霧で隠れるので、霧のため
  // だけに、見ている所の少し上にカメラがあることにして送る。
  Camera fog_camera_;
  CEnvironmentCube environment_;
};

#endif  // SRC_TOOLS_TOP_VIEW_CAMERA_H_
