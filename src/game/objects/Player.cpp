//----------------------------------------------------------------------------
//! @file  Player.cpp
//! @brief プレイヤーが操作するキャラクター Player の実装
//----------------------------------------------------------------------------
#include "Player.h"

#include <cfloat>      // FLT_EPSILON
#include <chrono>      // マイクロ秒から秒への変換
#include <cmath>       // std::sin、std::cos
#include <iostream>    // std::cout

#include "../input/LookController.h"           // GetGameObject<LookController> の型の判定と、向きの読み取りに完全な型が必要
#include "../../system/CGmdlMesh.h"            // モデルファイルの読み込み
#include "../../system/CGmdlMeshRenderer.h"    // m_renderer の作成と破棄に完全な型が必要
#include "../../system/CShader.h"              // ShaderManager に登録するシェーダーの型
#include "../../system/imgui/imgui.h"          // ImGui::SliderFloat
#include "../../system/Inputmanager.h"         // キー入力の CInputManager と、DIK_W などのキー番号
#include "../../system/meshmanager.h"          // ShaderManager
#include "../../system/renderer.h"             // Renderer::SetWorldMatrix

namespace
{
    //============================================================================
    //! @name 見た目の素材
    //============================================================================
    //!@{

    //! 実行ファイルの作業フォルダからの相対パス。テクスチャはこのファイルの中に入っている
    constexpr const char* MODEL_PATH = "assets/model/player/playerPBR.gmdl";

    //! ShaderManager に登録する名前。同じシェーダーを使うほかのゲームオブジェクトと名前をそろえる
    constexpr const char* SHADER_KEY = "Pbr";

    //!@}
    //============================================================================
    //! @name 調整用のスライダーの端
    //============================================================================
    //!@{

    //! スライダーで選べる一番遅い速さ（メートル毎秒）。0 だと動かなくなり、触って確かめられなくなる
    constexpr float MIN_MOVE_SPEED_PER_SEC = 0.5f;

    //! スライダーで選べる一番速い速さ（メートル毎秒）。人が全力で走る約 8m/s まで試せる
    constexpr float MAX_MOVE_SPEED_PER_SEC = 8.0f;

    //! スライダーで選べる一番小さい加速度（メートル毎秒毎秒）。3 では走る速さ 3m/s まで約 1 秒かかり、これより小さい値では、キーを押してから動き出すまでが遅すぎて操作に使えない
    constexpr float MIN_ACCELERATION_PER_SEC2 = 3.0f;

    //! スライダーで選べる一番大きい加速度（メートル毎秒毎秒）。100 では走る速さ 3m/s まで約 2 フレームで、加速と減速の無い動きとほぼ同じ見た目を試せる
    constexpr float MAX_ACCELERATION_PER_SEC2 = 100.0f;

    //! スライダーで選べる一番小さい回る割合。0 だと体が回らなくなる
    constexpr float MIN_TURN_RATE_PER_FRAME = 0.05f;

    //!@}

}    // namespace

//----------------------------------------------------------------------------
//! 所有者のシーンを指定した生成
//----------------------------------------------------------------------------
Player::Player(SceneBase* owningScene)
    : Character(owningScene)
{
}

//----------------------------------------------------------------------------
//! m_renderer の破棄。CGmdlMeshRenderer の完全な型が必要なため、定義は Player.cpp に置く
//----------------------------------------------------------------------------
Player::~Player() = default;

//----------------------------------------------------------------------------
//! シーンに入ったときの準備
//----------------------------------------------------------------------------
void Player::Init()
{
    // ほかのゲームオブジェクトと同じシェーダーを使うため、先に登録されている場合は作り直さない
    if (!ShaderManager::Contains(SHADER_KEY))
    {
        std::unique_ptr<CShader> shader = std::make_unique<CShader>();
        shader->Create("shader/pbrVS.hlsl", "shader/pbrPS.hlsl");
        ShaderManager::Register<CShader>(SHADER_KEY, std::move(shader));
    }

    // 読み込みに失敗した場合はモデルを描かずにゲームを続け、原因をコンソールに残す
    CGmdlMesh mesh{};
    if (!mesh.Load(MODEL_PATH))
    {
        std::cout << "Player: " << MODEL_PATH << " を読み込めなかった: " << mesh.GetLastError() << std::endl;
        return;
    }

    // 頂点・インデックス・テクスチャは CGmdlMeshRenderer::Init で m_renderer 側へ移されるため、mesh は Init を抜けたときに破棄してよい
    m_renderer = std::make_unique<CGmdlMeshRenderer>();
    m_renderer->Init(mesh);
}

//----------------------------------------------------------------------------
//! 1フレームぶんの状態の更新
//----------------------------------------------------------------------------
void Player::Update(std::uint64_t deltaTimeMicrosec)
{
    // 土台から渡される時間はマイクロ秒の整数のため、メートル毎秒の速さと掛けられる秒の小数に直す
    const float deltaTimeSec = std::chrono::duration<float>(std::chrono::microseconds(deltaTimeMicrosec)).count();

    // 見る向きがわからないと画面の奥がどちらか決まらないため、LookController が無いフレームは歩かない
    const LookController* lookController = m_ownerscene->GetGameObject<LookController>();
    if (lookController == nullptr)
    {
        return;
    }

    // W で画面の奥へ進むよう、キーの向きを、見る向き（Yaw）の前と右に置き換える
    // 前と右は Y が 0 で長さ 1、しかも直角なので、斜めに押しても長さ 1 のまま（正規化し直さなくてよい）
    const float     yawRad          = lookController->GetYawRad();
    const Vector3   forward         = Vector3(std::sin(yawRad), 0.0f, std::cos(yawRad));
    const Vector3   right           = Vector3(std::cos(yawRad), 0.0f, -std::sin(yawRad));
    const MoveInput moveInput       = ReadMoveInput();
    const Vector3   moveDirection   = forward * moveInput.m_direction.z + right * moveInput.m_direction.x;
    const float     moveSpeedPerSec = moveInput.m_isWalking ? m_walkSpeedPerSec : m_runSpeedPerSec;

    MoveInDirection(moveDirection, moveSpeedPerSec, m_accelerationPerSec2, deltaTimeSec);
    TurnToward     (moveDirection, m_turnRatePerFrame);
}

//----------------------------------------------------------------------------
//! WASD キーと Shift キーからの、移動の入力の読み取り
//----------------------------------------------------------------------------
Player::MoveInput Player::ReadMoveInput() const
{
    const CInputManager& input = CInputManager::GetInstance();

    // 逆向きのキーを同時に押した場合に打ち消し合うよう、代入ではなく足し引きにする
    Vector3 direction{};
    if (input.IsKeyPressed(DIK_W))
    {
        direction.z += 1.0f;
    }
    if (input.IsKeyPressed(DIK_S))
    {
        direction.z -= 1.0f;
    }
    if (input.IsKeyPressed(DIK_D))
    {
        direction.x += 1.0f;
    }
    if (input.IsKeyPressed(DIK_A))
    {
        direction.x -= 1.0f;
    }

    // 斜めのときに速くならないよう長さを1にそろえる。長さ0は向きが無く長さ1にできないため、そのまま返す
    if (direction.LengthSquared() >= FLT_EPSILON)
    {
        direction.Normalize();
    }

    const MoveInput moveInput
    {
        .m_direction = direction,                         // 長さ 1 にそろえた向き。どのキーも押していない場合は長さ 0
        .m_isWalking = input.IsKeyPressed(DIK_LSHIFT),    // ふだんは走り、Shift を押している間だけ静かに歩く
    };
    return moveInput;
}

//----------------------------------------------------------------------------
//! プレイヤーの描画
//----------------------------------------------------------------------------
void Player::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
    if (m_renderer == nullptr)
    {
        return;
    }

    ShaderManager::Get<CShader>(SHADER_KEY)->SetGPU();

    // Renderer::SetWorldMatrix の引数が const ではないポインターのため、m_srt.GetMatrix の結果をいったんローカル変数に置く
    Matrix4x4 world = m_srt.GetMatrix();
    Renderer::SetWorldMatrix(&world);

    m_renderer->DrawPbr();
}

//----------------------------------------------------------------------------
//! シーンから消えるときの後片付け
//----------------------------------------------------------------------------
void Player::Dispose()
{
    // m_renderer はデストラクターで破棄されるため、ここで解放するものはない
}

//----------------------------------------------------------------------------
//! 歩く速さ・走る速さ・加速度・回る割合のスライダーの表示
//----------------------------------------------------------------------------
void Player::DrawDebugUI()
{
    ImGui::SeparatorText("Player");

    // 端を決まった数にし、どのスライダーを動かしても、ほかのスライダーのつまみの位置が変わらないようにする。歩くと走るは端が同じなので、つまみの位置をそのまま見比べられる
    // AlwaysClamp：Ctrl+クリックで数字を打ったときも、端の外に出さない
    ImGui::SliderFloat("Walk Speed (m/s)",     &m_walkSpeedPerSec,     MIN_MOVE_SPEED_PER_SEC,    MAX_MOVE_SPEED_PER_SEC,    "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Run Speed (m/s)",      &m_runSpeedPerSec,      MIN_MOVE_SPEED_PER_SEC,    MAX_MOVE_SPEED_PER_SEC,    "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Acceleration (m/s^2)", &m_accelerationPerSec2, MIN_ACCELERATION_PER_SEC2, MAX_ACCELERATION_PER_SEC2, "%.1f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Turn Rate (/frame)",   &m_turnRatePerFrame,    MIN_TURN_RATE_PER_FRAME,   1.0f,                      "%.2f", ImGuiSliderFlags_AlwaysClamp);
}
