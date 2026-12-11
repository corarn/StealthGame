//----------------------------------------------------------------------------
//! @file  postExposureCS.hlsl
//! @brief グループごとの明るさの合計から、画面の平均の明るさと露出を決めるコンピュートシェーダー
//----------------------------------------------------------------------------
// 1つのグループ（256 スレッド）だけで動かす
// 露出は、目が慣れるように、前のフレームの値から少しずつ近づける。考え方は授業の ps_exposure_adapt.fx と同じ

//! グループのスレッド数。半分ずつ足すため、2 の累乗にする
static const uint THREAD_COUNT = 256;

//! 平均の明るさを、表示でこの明るさに合わせる。授業は 0.3。夜のステルスで暗さを残すため、0.10 にした
static const float KEY_VALUE = 0.10f;

//! 露出（log2）の下限。明るい灯りを真正面から見ても、画面が真っ黒にならない値
static const float MIN_LOG2_EXPOSURE = -3.0f;

//! 露出（log2）の上限。真っ暗な所で、暗い色まで持ち上げて昼のように見せないための値
//! 3.0（8 倍）では夜空が明るい青になって光りすぎ、0.5（約 1.4 倍）では手本より暗くなったため、1.5（約 2.8 倍）にした
//! 手本は露出を 1.2 倍で固定しているが、灯りと環境光を強めて描いているため、同じ倍率では暗すぎる
static const float MAX_LOG2_EXPOSURE = 1.5f;

//! 暗い所に入って露出を上げるときの時定数（秒）。人の目は暗さに慣れるほうが遅いため、下げるときより長くした
static const float OPEN_UP_SECONDS = 0.8f;

//! 明るい所に出て露出を下げるときの時定数（秒）
static const float CLOSE_DOWN_SECONDS = 0.3f;

//! [b0]: PostProcess.cpp の ExposureConstants の値
cbuffer ExposureConstants : register(b0)
{
    float m_deltaTimeSec;    //!< 前のフレームからの時間（秒）
    uint  m_groupCount;      //!< postLuminanceCS.hlsl が書いたグループの数
    uint  m_isFirstFrame;    //!< 0 以外のときは、少しずつ近づけずに目標の露出にそのまま合わせる
    float m_padding;         //!< (未使用) 16 バイトにそろえるための埋め合わせ
}

//! [t0]: postLuminanceCS.hlsl が書いた、グループごとの合計
StructuredBuffer<float2> groupSums : register(t0);

//! [u0]: 露出の状態。フレームをまたいで残る。[x]: 今の露出（log2）  [y]: 画面の平均の明るさ（log2）
RWStructuredBuffer<float2> exposureState : register(u0);

//! グループの中の合計を求める作業場所
groupshared float2 sharedSums[THREAD_COUNT];

[numthreads(THREAD_COUNT, 1, 1)]
void main(uint groupIndex : SV_GroupIndex)
{
    // グループの数がスレッドの数より多くてもよいように、1つのスレッドが 256 個おきに足す
    float2 sum = float2(0.0f, 0.0f);
    for(uint i = groupIndex; i < m_groupCount; i += THREAD_COUNT) {
        sum += groupSums[i];
    }
    sharedSums[groupIndex] = sum;
    GroupMemoryBarrierWithGroupSync();

    [unroll] for(uint stride = THREAD_COUNT / 2; stride > 0; stride >>= 1) {
        if(groupIndex < stride) {
            sharedSums[groupIndex] += sharedSums[groupIndex + stride];
        }
        GroupMemoryBarrierWithGroupSync();
    }

    if(groupIndex == 0) {
        const float log2Average = sharedSums[0].x / max(sharedSums[0].y, 1.0e-6f);
        const float log2Target  = clamp(log2(KEY_VALUE) - log2Average, MIN_LOG2_EXPOSURE, MAX_LOG2_EXPOSURE);
        const float log2Current = exposureState[0].x;

        float log2Next = log2Target;
        if(m_isFirstFrame == 0) {
            // 1 - exp(-時間 / 時定数) は、フレームの速さが変わっても、同じ秒数で同じだけ近づく割合
            const float seconds = log2Target > log2Current ? OPEN_UP_SECONDS : CLOSE_DOWN_SECONDS;
            const float rate    = 1.0f - exp(-m_deltaTimeSec / seconds);
            log2Next            = log2Current + (log2Target - log2Current) * rate;
        }
        exposureState[0] = float2(log2Next, log2Average);
    }
}
