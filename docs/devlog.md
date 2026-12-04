# ステルスゲーム 開発ログ

3D ステルスゲーム（就職作品・2作目）の開発記録。11/26 に新しいリポジトリで作り直した。

**このログの目的**は日記ではなく、**ポートフォリオの材料を溜めること**。
半年後に「なぜこう作ったのか」を思い出せる形で残す。特に **「判断と理由」** は、
後から絶対に思い出せないので、その日のうちに書く。

**書き方**：1サイクルごとに書く（「質問 → 解説 → 実行 → 振り返り」。`作り直しの計画.md`）。3行でもいい。

- 計画：`企画シート.md`・`作り直しの計画.md`（同じフォルダ）
- 11/21〜11/25 の記録：古いリポジトリ `StealthGame-old` の `docs/devlog.md`（企画を決めた日の判断と理由もそこにある）
- 環境: Windows 11 / Visual Studio / DirectX 11 / C++ / 鈴木先生の授業の土台（GP23 PBR・BC7 版）

---

## 2026-11-26（木）新しいリポジトリで、最低限の土台から作り直した（サイクル1）

### やったこと
- 古いリポジトリを `StealthGame-old` にしまった（GitHub とパソコンのフォルダの名前を変えた）
- 鈴木先生の土台（10/17 の GP23 PBR・BC7 版）から、最低限だけを持ってきて `StealthGame` を作った
  - 持ってきた：`system/`・`utility/`・`shader/`・入口（main・Application・game・fpscontrol）・`gameobject.h`
  - 外した：`assets/`（969MB）・デモの物（enemy・field・player・wall・`.bak`）・デモのシーン・ビルドでできるもの。約 1,000MB → 約 4MB
  - 空の `GameScene` を `src/game/scenes/` に置いて、`game.cpp` で最初に開くシーンにした
- ビルドして、何もない画面が出るのを確かめた
- GitHub に公開のリポジトリ `StealthGame` を作って push した
- 古い devlog は持ってこずに、この devlog を新しく始めた
- Obsidian のノートを分けた：古いものは `ステルスゲーム-old`（ノートの頭は `STold`）として残し、`ステルスゲーム` は新しいリポジトリから作り直した。先生の土台のノートの `//▷` は、コードが同じなので新しいほうにも引き継いだ

| コミット | 内容 |
|---|---|
| `512c44d` | 鈴木先生の土台（GP23 PBR・BC7 版）から最低限だけで StealthGame を作った |

### 詰まったこと・解決
- このパソコンに GitHub CLI（`gh`）が入っていなかった → ブラウザで GitHub のリポジトリを作って、git で push した

### 判断と理由
<!-- 後から絶対に思い出せない。ここだけは必ず書く -->
- **計画を変えて、全部ではなく最低限だけ持ってきた**：計画では「デモをそのまま全部コピーして、図を描いてから削る」だった。でも、今後使わないものがいっぱい入っていて、ファイルが重たくなる。使うときに、元の場所からコピーして持ってくればよい
- **土台の部品（`system/`）は全部残した**：計画で「土台は書き直さない」と決めている。`system/` は 4MB しかないので、残しても重さはほとんど変わらない（1,000MB のうちの 99% は `assets/`）。どの部品が要るかは、C で図を描いてからでないと決められない。部品どうしは `#include` でつながっているので、今削るとビルドが壊れるおそれもある
- **コードを `src/` にまとめた**：先生の土台と自分のコードを分けるため。自分のコードは `src/game/`、それ以外は先生の土台。面接官がリポジトリを開いたときに、どこからが自分のコードかが一目でわかる
- **Obsidian の古いノートは消さずに、別の名前（ステルスゲーム-old・STold）で残した**：もし詰まったときに見返せるように。古いコードに付けた `//▷` の解説は、消すと元に戻せない。名前の頭を変えたのは、新しいノートと `[[リンク]]` がぶつからないようにするため
- **devlog を新しく始めた**：プロジェクトも一から始めたから。リポジトリと devlog を1対1にした。前の判断と理由・要復習は古いほうに分かれるので、いちばん上に古い devlog の場所を書いた

### 理解できていなかったこと（要復習）
- **シーンを名前で呼ぶ仕組み**：`game.cpp` が `SetCurrentScene("GameScene")` と文字列で呼ぶ → `SceneClassFactory` が、登録された名前の表からシーンを作る。名前は `REGISTER_CLASS(GameScene)` で登録する。このマクロは、プログラムが始まるとき（main より前）に動く変数を作って、その中で登録している
- **`.vcxproj.filters`**：VS のソリューションエクスプローラーに並べる「仮のフォルダ」の設定。本物のフォルダとは関係ない。今回は持ってこなかったので、「すべてのファイルを表示」で本物のフォルダの形で見る
- **git の「LF will be replaced by CRLF」**：先生のファイルの一部は改行が LF（Mac・Linux 式）。git が取り出すときに Windows 式の CRLF にする設定なので、その知らせ。中身は変わらない

### 振り返り（作り直しの型）
- 図と実際のコードの違い：このサイクルは図を描いていない（コピーと設定だけ）
- 4つの視点：① できないことをできるようにする（まず動かす）。何もない画面が出るところまで

### 次
- サイクル2（C1）：`main` → `Application` → シーン → `GameObject` の流れを、自分でシーケンス図に描く
- 後に回したこと
  - `GameScene` の関数名（`update` など）が小文字のまま。土台の `IScene` の名前をそろえるときに直す（`TODO:` を書いた）

---

## 2026-11-26（木）② 土台の流れをシーケンス図にした（サイクル2・C1）

### やったこと
- 土台の「起動」の流れを、手書きのシーケンス図に描いた（4回描き直した）。下の「起動」の図は、手書きの図を AI に Mermaid へ書き写してもらったもの。矢印の文字には関数名を足した
- 「毎フレーム」と「終了」の流れは、AI に Mermaid で描いてもらった
- 作り直しの計画の C1 を変えた（自分で描くのは起動だけにした）
- コードは変えていない

### 図：起動（自分で描いた）

```mermaid
sequenceDiagram
    participant main
    participant app as app : Application
    participant game as game.cpp
    participant sm as SceneManager
    participant factory as SceneClassFactory
    participant scene as GameScene
    participant obj as GameObject

    Note over main,factory: main より前に REGISTER_CLASS(GameScene) が、GameScene の作り方を SceneClassFactory に登録しておく
    main->>app: Run() 実行
    app->>app: InitApp() ウィンドウを表示
    app->>app: MainLoop() ループ
    app->>game: gameinit() 準備
    game->>sm: Init() 初期化
    game->>sm: SetCurrentScene("GameScene") シーン選択
    sm->>factory: create("GameScene") シーンを生成
    factory-->>sm: 作ったシーン
    sm->>scene: init()
    rect rgba(29, 158, 117, 0.18)
        Note over scene,obj: これから作る（土台にない。GameScene を SceneBase の子にしてから）
        scene->>scene: addGameObject() 物を足す
        scene->>obj: init()
    end
```

### 図：毎フレーム（AI に描いてもらった）

```mermaid
sequenceDiagram
    participant app as app : Application
    participant game as game.cpp
    participant sm as SceneManager
    participant scene as GameScene
    participant obj as GameObject

    loop ウィンドウが閉じられるまで（1秒に約60回）
        Note over app: Windows からの知らせが無いときだけ gameloop を呼ぶ
        app->>game: gameloop()
        game->>game: gameupdate(deltatime)
        game->>sm: Update(deltatime)
        sm->>scene: update(deltatime)
        rect rgba(29, 158, 117, 0.18)
            Note over scene,obj: これから作る（土台にない）
            scene->>obj: update(deltatime)
        end
        game->>game: gamedraw(deltatime)
        game->>sm: Draw(deltatime)
        sm->>scene: draw(deltatime)
        rect rgba(29, 158, 117, 0.18)
            scene->>obj: draw(deltatime)
        end
    end
```

### 図：終了（AI に描いてもらった）

```mermaid
sequenceDiagram
    participant main
    participant app as app : Application
    participant game as game.cpp
    participant sm as SceneManager
    participant scene as GameScene

    Note over app: × を押す → WM_QUIT が届いて while を抜ける
    app->>game: gamedispose()
    game->>sm: Dispose()
    sm->>scene: dispose()
    app->>app: TermApp()
    app->>app: TermWnd()
    app-->>main: Run() が終わって戻る
```

- 3枚とも、Renderer・入力（CInputManager）・DebugUI・Windows の関数（CreateWindowEx など）は省いた

### 詰まったこと・解決
- 最初の図で `main` → `SceneManager` に矢印を引いた → `main.cpp` を開くと、`Application` を作って `Run()` を呼ぶだけだった。予想で描かずに、**ファイルに書いてある行だけを矢印にする**
- 箱に `Application::Run` と書いた → 箱は「人」（`app : Application`）、関数は矢印に書く
- 「ループ」と「ウィンドウ」の順番を逆に描いた → `Run()` の中は `InitApp()`（ウィンドウ）→ `MainLoop()`（ループ）→ `TermApp()`（片付け）の順。ウィンドウが無いと、ゲームを映す場所が無い
- `gameinit()` がどこで呼ばれているかわからなかった → `Application.cpp` の `MainLoop()` の中、`while` の前（196行目）。関数名の上で **F12（定義へ移動）** を押すと中身に飛べるので、「F12 → 上から読む → 次の関数名で F12」をくり返すと矢印が順に見つかる

### 判断と理由
<!-- 後から絶対に思い出せない。ここだけは必ず書く -->
- **`GameObject` も図に入れた**：継承のときに使うと思ったから。`gameobject` には中身のない関数（`= 0`）が4つあって、Player や Enemy は必ずこれを継承する。ただし、`GameObject` の `update`・`draw` を呼ぶコードは土台にも先生のデモにも無かったので、緑の箱「これから作る」で囲んだ。次に自分で設計するところになる
- **土台の図は「起動」だけ描いて、「毎フレーム」「終了」は AI に描いてもらった**：土台の図はポートフォリオに載せない。授業のポートフォリオ例（GM31 04 の p13・p14）も、載っているシーケンス図は「当たり判定」「敵AI」のようなゲームの中身。この図の目的は「自分のコードが土台のどこにつながるか」を知ることなので、`GameScene` が呼ばれるところまでわかれば足りる。毎フレームの形は、起動の図の `gameloop → gameupdate → gamedraw` とほとんど同じ
- **Renderer・入力・DebugUI・Windows の関数は描かなかった**：シーンの流れとは別の脇役。全部描くと矢印が何十本にもなって、シーンまでたどり着かない
- **図は devlog に Mermaid で残した**：Obsidian に写るのは devlog だけ（`stealth_only.sh`）。Obsidian は Mermaid をそのまま図にできる

### 理解できていなかったこと（要復習）
- **1行を矢印にする読み方**：`.`・`->`・`::` の左が「誰に」、右が「何を（関数名）」。`obj->init()` なら「`obj` に `init()` を頼む」
- **戻りの点線**：`auto obj = …create(…)` の `obj =` は、作ってもらったものを受け取っているしるし。図では呼ばれた側から点線で戻す。値を返さない関数（`void`）は戻りを描かなくてよい
- **自分の関数を呼ぶときは、自分に戻る矢印**：`app` の `Run()` の中で `InitApp()` を呼ぶ、など
- **`getInstance()`**：`SceneClassFactory` の係を取り出すための決まった書き方（1つしか作らない物を取り出す。シングルトンという）。図には描かない
- **`gameloop()` は毎回呼ばれるわけではない**：`MainLoop()` は、Windows からの知らせ（マウス・ウィンドウの移動など）が来ていたら先にそちらを片付けて、来ていないときだけ `gameloop()` を呼ぶ
- **片付けは起動と逆向き**：シーンを片付けてから、ウィンドウを片付ける

### 振り返り（作り直しの型）
- 図と実際のコードの違い：最初の図は `main` → `SceneManager`（予想）だった。実際は `main` → `app` → `game.cpp` → `SceneManager` → `GameScene`。計画に書いていた `GameObject` も、実際には一度も呼ばれていなかった
- 4つの視点：① できないことをできるようにする。まだ作っていない。何が動いているかを知る段階

### 次
- C2（クラス図）をやるかどうかを、次のチャットの最初に決める（土台の図はポートフォリオに載せないので、同じ理由で減らせるかもしれない）
- `GameObject` を毎フレーム動かす仕組みを、図を先に描いてから作る（`GameScene` を `SceneBase` の子にする・「次に入れる箱」から本物の箱へ移す・`update`・`draw` を呼ぶ・`Destroy()` された物を消す）

---

## 2026-11-30（月）使うところだけクラス図にした（サイクル2・C2）

### やったこと
- 次の作業（`GameScene` を `SceneBase` の子にする）で使う5つのクラスだけ、クラス図を紙に描いた（3回描き直した）。下の図は、紙の図を AI に Mermaid へ書き写してもらったもの
- コードは変えていない

### 図：シーンと物のつながり

```mermaid
classDiagram
    SceneManager *-- IScene
    IScene <|-- SceneBase
    SceneBase <|-- GameScene
    SceneBase *-- gameobject
    gameobject o-- SceneBase
```

- `SceneBase <|-- GameScene` はこれから変える形。今の `GameScene` は `IScene` の子（`GameScene.h` 7行目）

### 詰まったこと・解決
- `unique_ptr` が見つからなかった → `.cpp` を探していた。メンバ変数の型は `.h` に書いてある（`scenemanager.h` 14行目）。`.cpp` には名前（`m_scenes`）しか出てこない
- `IScene.h` では `using` で型が隠れていた：`ObjectList`（30行目）→ `LayerArray`（31行目）→ `m_gameobjects`（33行目）。あだ名を元に戻すと `std::array<std::vector<std::unique_ptr<gameobject>>, 4>`
- 最初、シーケンス図の形（縦の点線）で描いた → クラス図には時間が無いので、箱と箱を線で直接つなぐ
- `SceneBase` の箱を2つ描いた → 同じクラスは図の中に1回だけ。線は全部その箱につなぐ
- 継承を ◇ で描いた → `: public` は「持つ」ではなく「子」なので △

### 判断と理由
<!-- 後から絶対に思い出せない。ここだけは必ず書く -->
- **C2 は使うところだけ（5つ）描いた**：次の作業で継承（`GameScene` を `SceneBase` の子にする）を使うので、その設計図になるから。土台全体の図は、C1 と同じ理由でポートフォリオに載せない
- **`GameScene` の親は、今の `IScene` ではなく、これから変える `SceneBase` で描いた**：今の形を写す図ではなく、次に作るものの設計図だから
- **図は紙で描いて、Mermaid への清書は AI に頼んだ**：勉強になるのは「どの線か・どっちに印を付けるか」を考えるところで、それは紙でできる。Mermaid の書き方まで覚えると時間がかかる（予定より1週間遅れている）。Mermaid にするのは、devlog と Obsidian に文字で残して、検索できるようにするため

### 理解できていなかったこと（要復習）
- **クラス図の3つの印**：「子」「持つ」「知っている」

  | 印 | 一言 | コードの形 |
  |---|---|---|
  | △ 継承 | A は B の子 | `class A : public B` |
  | ◆ コンポジション | 作って持つ。持ち主と一緒に消える | `std::unique_ptr<B>` |
  | ◇ 集約 | 知っているだけ。消さない | `B*` |

- **印は「えらいほう」に付く**：△ は親の側、◆◇ は持ち主・知っている側
- **`SceneBase` と `gameobject` のあいだは線が2本**：「シーンが物を作って持つ（◆）」と「物が自分のいるシーンを知っている（◇）」は両方本当
- **`using`**：長い型に短いあだ名を付ける書き方
- **`auto` は型を隠す**：`SceneManager::SetCurrentScene` の `auto obj` の本当の型は `std::unique_ptr<IScene>`

### 振り返り（作り直しの型）
- 図と実際のコードの違い：今の `GameScene` は `IScene` の子なので、物を入れる箱（`m_gameobjects`）を持っていない。`addGameObject()` も使えない。`SceneBase` の子にすると箱を受け継ぐが、箱の中の物に `update`・`draw` を呼ぶコードは `SceneBase` にも無い
- 4つの視点：① できないことをできるようにする。作る前に、自分のコードを土台のどこにつなぐかを決めた

### 次
- `GameScene` を `SceneBase` の子に変える（図の `SceneBase <|-- GameScene` をコードにする）
- 作り直しの計画の「③ 自分で Mermaid で図を描く」を、「紙で描く → AI が Mermaid に書き写す」に直すかどうかを決める
- 残りの日数でスケジュールを組み直す（計画の D1。1週目の分がまだ残っている）

---

## 2026-12-01（火）〜12-03（木）GameScene を SceneBase の子にして、物を毎フレーム動かす仕組みを作った

### やったこと
- スケジュールを組み直した：12/1〜12/3 物を動かす仕組み・Player・歩く/走る・カメラ／12/4〜12/5 アニメ／12/6〜12/8 ステージ・当たり判定・画面の流れ／12/9〜12/14 敵／12/15〜12/21 A*・状態・捕まる/ゴール／12/22〜 予備。麻酔銃は後回し
- AI に作ってもらった素材（プレイヤー・警備員・ステージのモデル、ステージの配置）を、先生の変換ツールで gmdl に変えて `assets/` に置いた（まだコミットしていない）
- 1つの機能を4つのステップに分けて作った
  1. `GameScene` の親を `IScene` から `SceneBase` に変えた
  2. `Character`（Player と Enemy の共通の親）と `Player` を作り、`GameScene::Init` で `AddGameObject<Player>(0)` を呼んだ。コンソールに `Player::Init` と出た
  3. `SceneBase` に、全員の Update・Draw を呼ぶループを足した（新しいファイル `src/system/IScene.cpp`）。`GameScene` の Update・Draw から親の版を呼ぶ
  4. `Destroy()` された物に `Dispose` を呼んでから消す仕組みを足した
- 自分のコードに出てくる土台の名前を大文字始まりにそろえた：`IScene` の4つの関数・`gameobject` → `GameObject`・`addGameObject` → `AddGameObject`・`isDestroyed` → `IsDestroyed`
- 先生の md の形（Doxygen）でコメントを付けた

| コミット | 内容 |
|---|---|
| `289c567` | GameScene を SceneBase の子にした |
| `c5fe047` | IScene の関数名を大文字始まりにそろえた |
| `230d0aa` | GameScene の関数の説明を体言止めにそろえた |
| `3cf371a` | GameScene の @brief とクラスの説明を、役割がわかる形にした |
| `3238eb3` | gameobject の関数名を大文字始まりにそろえた |
| `828b3f2` | gameobject のクラス名を GameObject にそろえた |
| `9152563` | GameScene の関数を呼ばれる順に並べ替えた |
| `35c2bef` | IScene の addGameObject を AddGameObject にした |
| `063621f` | Player を作ってシーンに入れた |
| `a190482` | SceneBase に全員の Update・Draw を呼ぶ仕組みを足した |
| `72e8856` | GameObject の isDestroyed を IsDestroyed にした |
| `af6e834` | SceneBase に Destroy した物を消す仕組みを足した |
| `43e9157` | Character・Player・GameScene にコメントを付けた |
| `08fd03c` | IScene.cpp にコメントを付けた |

### 詰まったこと・解決
- `SceneBase` の子にしたら C2338（不完全な型は消せない）が出た → `GameScene.cpp` で `gameobject.h` を読んだ。`SceneBase` が持つ `std::unique_ptr<GameObject>` を消すには、`GameObject` の中身が要る
- コンストラクタが書けなかった → シーンの住所を「Player → Character → GameObject」とバトンのように渡す図で理解した。手本は GM11 6/01 の `player(IScene* scene) :gameobject(scene) {}`
- Visual Studio で保存したつもりの変更が、ファイルに入っていなかった → 見せる前に「すべて保存」（Ctrl + Shift + S）をする
- 名前を置き換えるコマンドで、ファイルの改行が CRLF から LF に変わった → CRLF に戻した。書き換えたあとは、CR と LF の数を毎回数える

### 判断と理由
<!-- 後から絶対に思い出せない。ここだけは必ず書く -->
- **シェーダー・モデル・アニメは AI に作ってもらった素材を使う**：一から作るのは、残りの日数では無理。自分で作るのはゲームの仕組み（C++）に絞る。アニメの再生は AI に書いてもらい、土台（`src/system/`）に置く（別の機能として、別のチャットで）
- **土台の名前は、自分のコードに出てきたときに大文字始まりにそろえた**：CL15 10/28 で「鈴木先生のコードの名前はわざとバラバラ。気になるなら自分たちで直せ」と言われた。GP11 6/17 でも「関数名はパスカルケース」と習った。1か所でも残ると上書きにならないので、宣言・上書き・呼び出しを同時に直した
- **`addGameObject` は `AddObject`（先生の最新版）ではなく `AddGameObject` にした**：同じクラスの `GetGameObject` と形をそろえるため
- **コメントは先生の md の形にした**：@name の名前は、授業のコード（CameraView）と同じく、すぐ上の親の名前（「SceneBase の継承関数」）。説明は先生の md どおり体言止め
- **Character を今作った**：12/19 にワンループを作ったあとも、機能をどんどん足していく予定。Player と Enemy の共通の動き（待機・歩く・走る・しゃがむ・死ぬ・銃を撃つ）をあとから動かすより、今親を作っておくほうが手間が少ない
- **Character の4つの関数は書かずに、純粋仮想関数のまま残した**：共通の中身がまだ無いので、書き忘れをビルドで止められる純粋仮想関数のままにした。共通の中身ができたら仮想関数にする（GM12 11/26「純粋仮想関数と仮想関数の違い」。Unreal の AActor::Tick は中身のある仮想関数）
- **HP（maxHp）は今は持たせない**：HP の値を決める材料がまだ無いから
- **4つの関数は呼ばれる順（Init → Update → Draw → Dispose）に並べた**：上から読んだときに、生まれてから消えるまでの流れと同じになるから。先生の md に決まりはなく、土台の中でもバラバラだった
- **コンストラクタの引数の名前は `owningScene`**：Unreal の `ULevel::OwningWorld` に合わせた。`gameScene` だと、型（どのシーンでもいい `SceneBase*`）と名前（ゲーム本編だけ）がずれる
- **シーンは const 参照で受け取らない**：CL15 の const 参照は「読むだけの引数」の決まり。シーンは、あとで弾を足すなど書き換える
- **ループは GameScene ではなく SceneBase（土台）に置いた**：シーンはタイトル画面などこれから必ず増える。そのたびに同じループを書くのは効率が悪い。このプロジェクトは自分のものなので、土台も直してよい（就職作品の CLAUDE.md に「共通する仕組みは土台に足してよい」と書き足した）。鈴木先生の新しい版（GM12 資料）も SceneBase に同じ仕組みを持っている
- **子は最初に親の Update を呼ぶ形にした**：Unreal の `Super::Tick` と同じ形にしたかったから。呼び忘れると何も動かないので、呼ぶ行に理由のコメントを書いた
- **Update の中は「Update → 消す → 追加待ちを移す」の順にした**：作ったフレームのうちに画面に出る。Unity・Unreal も同じ方向だった
- **消す前に Dispose を呼ぶ**：作るとき Init、消すとき Dispose が必ず1回ずつ対になるようにするため
- **ステップ4（消す仕組み）は後回しにせず、この機能の中で作った**：決めた順序どおりに最後までやりたかったから
- **IScene.cpp は UTF-8（BOM あり）・CRLF にして、先生の md の形でコメントを付けた**：土台のフォルダにあるが、中身は自分で決めたもの。面接でコードを見せたときに理由がその場で読めるように
- **決まりに無いことを選ぶときは、CL15・GP11 の書き方を手本にする**：授業でやっていて見慣れているから。決まり（先生の md ＋ 自分の読み替え）そのものは変えない

### 理解できていなかったこと（要復習）
- **純粋仮想関数と仮想関数の違い**：中身があるかどうか。純粋仮想関数（`= 0`）は子に書くことを強制し、そのクラスは作れない。仮想関数は「ふつうはこう動く。変えたい子は変えてよい」。「オーバーライドできるかどうか」の違いではない（どちらもできる）
- **子のコンストラクタは、すぐ上の親にだけ渡す**：初期化子リスト（`: Character(owningScene)`）で書く。書かないと親の「引数なし」が選ばれ、土台では `= delete` なので C2280 になる
- **`explicit`**：引数が1つのコンストラクタに付ける。勝手な型変換で呼ばれないようにする
- **イテレータの無効化**：範囲 for で回している途中の vector に物を足すと、vector が中身を別の場所に移すことがあり、ループが今どこを指しているかわからなくなる。だから追加待ちの箱に分けてある
- **`std::erase_if` とラムダ式**：条件に合う物を全部消す関数（C++20）。条件は `[](…){ return …; }` のラムダ式（その場で書く名前の無い関数）で渡す
- **循環 include**：`gameobject.h` は `IScene.h` を読んでいる。`IScene.h` から `gameobject.h` を読むと読み合いになるので、中身は `.cpp`（IScene.cpp）に書いて、そこで読む

### 振り返り（作り直しの型）
- 図と実際のコードの違い：11/30 のクラス図のとおり、`GameScene` を `SceneBase` の子にできた。図を描いたときに気づいた「箱の中の物に Update を呼ぶコードが SceneBase に無い」は、今回 SceneBase に足した
- 4つの視点：① できないことをできるようにする。物を作って入れれば、毎フレーム動いて描かれるところまで

### 次
- 新しいチャット `MMDD_モデルを出す`：Player のモデル（`playerPBR.gmdl`）を画面に出して、カメラを向ける。そのあとステージのモデル
- 後に回したこと
  - `GameScene.h`・`GameScene.cpp`・`IScene.h`・`gameobject.h` などの改行が LF になっている。どう直すか決める
  - `assets/` をコミットするか決める（ステージは 90MB。素材の使ってよい範囲もまだ確かめていない）
  - `main.cpp` の空白だけの変更をどうするか決める
  - 企画シートのスケジュールと、作り直しの計画の D1 を、今回組み直した日程に直す
  - 作り直しの計画の「③ 自分で Mermaid で図を描く」を「紙で描く → AI が Mermaid に書き写す」に直すか決める
  - アニメの再生（AI が書いて土台に置く）は別のチャットで

---

## 2026-12-03（木）〜12-04（金）カメラ・光・プレイヤー・ステージを画面に出した

### やったこと
- スケジュールを組み直した：全体を1日後ろにずらし、土日（12/5・12/6）で取り戻して、12/7（月）から元の日程に戻す
  - 12/3（木）〜12/4（金）：モデルを出す・歩く/走る・カメラ
  - 12/5（土）〜12/6（日）：アニメ ＋ 遅れた1日分
- カメラ（FollowCamera）の形を、選択肢を比べて決めた
- 名前はできるだけ UE にそろえた
  1. `FollowCamera`（`src/game/camera/`・レイヤー0）：プレイヤーの後ろ上から映す。`Camera` と `CEnvironmentCube` を値で持つ
  2. `DirectionalLight`（`src/game/lighting/`・レイヤー0）：`stage.json` の月の光
  3. `Player`（レイヤー1）：`playerPBR.gmdl` を PBR シェーダーで描く。`stage.json` の出現位置 (-41, 0, -31)・向き 45° に置く
  4. `Stage`（`src/game/objects/`・レイヤー1）：`stagePBR.gmdl` を原点にそのまま置く
- 節目ごとのスクショを `記録\画像\` に残した（ポートフォリオに使えるかもしれないため）

| コミット | 内容 |
|---|---|
| `993aa8e` | FollowCamera を追加：プレイヤーを後ろ上から映すカメラ |
| `567de51` | DirectionalLight を追加：ステージ全体を照らす月の光 |
| `d0f2f51` | Player のモデルを表示し、出現位置に置く |
| `636f1ab` | Stage を追加：ステージのモデルを表示 |

### 詰まったこと・解決
- プレイヤーの体だけが真っ黒だった（髪は見えた）→ モデルファイルの金属度（metallic）が 1.0 になっていた。先生の PBR シェーダー（`pbrPS.hlsl`）は周りの景色の映り込み（IBL）を使わないので、金属には拡散反射も環境光も付かず、ほぼ黒になる。ステージは24個の材質がすべて 1.0、警備員も1個が 1.0 だった → ファイルの金属度 1.0 だけを 0.0 に書き換えた（銃の鉄 0.9 などは、わざと付けた値なので残した）
  - 1.0 になった理由は推測（確かめていない）：元の形式（glTF）では、金属度は数字とテクスチャを掛け合わせて決まり、数字の初めの値が 1.0。変換したときに、数字だけが残ったのだと思う

### 判断と理由
<!-- 後から絶対に思い出せない。ここだけは必ず書く -->
- **カメラと光は、GameScene が直接持たずに GameObject にしてシーンの一覧に入れた**：現場（Unity・Unreal はカメラも光も「シーンに置く物の1つ」）と、先生の「シーンが全オブジェクトを持つ」に合わせたいから。現場に入ったときに考え方が入りやすくなる。先生のデモ（`MyModelScene`）は、シーンが直接持つ形だった
- **カメラと光はレイヤー0、見える物はレイヤー1**：土台はレイヤー0から順に Draw を呼ぶ。視点と光は、何かを描く前に GPU へ送る必要があるから
- **CEnvironmentCube（カメラの位置と露出を PBR シェーダーへ送る係）はカメラが持つ**：Unreal の形（`UCameraComponent` が露出を含む `PostProcessSettings` を持つ）。Unity は露出を別の物（Volume）に置く形で、現場でも分かれていた
- **FollowCamera は Player に持たせず、独立した物にした**：UE の Third Person テンプレートは、プレイヤーがカメラ（`CameraBoom`・`FollowCamera`）を部品として持つ。でも、そうするとカメラを確定させるために、Player の Update の中で GPU に送ることになる。「GPU に送るのは Draw」という分け方を崩したくないから
  - 代わりに、映す位置は Update ではなく Draw で決める。カメラはレイヤー0なので、Update で決めると、プレイヤーが動く前の位置しか読めない
- **クラス名は `FollowCamera`**：UE の Third Person テンプレートと同じ名前。`CameraController`（Unity の公式教材の名前）も考えたが、できるだけ UE にそろえたかった
- **`src/game/camera/` に置いた**：objects/ は見える物、カメラは見えない物だから。光も見えない物なので `src/game/lighting/` に置いた（仮）
- **メンバ変数は `m_camera`・`m_environment`**：型の名前（`Camera`・`CEnvironmentCube`）とそろって読みやすいから。UE の名前（`m_cameraComponent` など）にすると、型の名前と中身がずれる
- **定数の名前は UE の SpringArm にそろえた**：`TARGET_OFFSET`（`USpringArmComponent::TargetOffset`）・`TARGET_ARM_LENGTH`（`TargetArmLength`）
- **金属度はコードではなく、モデルファイルの数字を直した**：原因がデータの側にあるから、データで直すのが筋だと思った。コードで直すと、モデルを読むクラス（Player・Stage・これから作る敵）が増えるたびに同じ直しを書くことになり、読む側がファイルの中の間違いを知っていないといけなくなる
  - 弱いところ：モデルを変換し直すと、また 1.0 に戻る。根本は変換の道具の設定で直すこと
- **仮で決めたこと（あとで決め直す）**
  - ステージのクラス名 `Stage`：UE ではステージの部品ごとに StaticMeshActor を置くので、同じ名前のものが無い
  - 環境光の強さ `AMBIENT` は 0.3（月の光だけだと影の側が真っ黒になるため）
  - AI 版にあった肩越しのずれ（0.55m）は入れていない
  - カメラはプレイヤーの向きの真後ろに、遅れずに付いていく（なめらかに追いかけるのは、カメラのステップで）

### 理解できていなかったこと（要復習）
- **FollowCamera::Draw の計算**：向き yaw のときの前方向は (sin, 0, cos)。それを見下ろす角度だけ下へ傾けて、注視点から逆向きに距離ぶん戻った位置にカメラを置く
- **PBR の金属度**：金属には拡散反射（面の色がそのまま見える光）が無い。このシェーダーには IBL が無いので、金属は光が真正面から当たった照り返ししか見えない
- **前方宣言した型を `std::unique_ptr` で持つときは、デストラクターを `.cpp` に書く**：消すときに中身の型が要るから（`Player::~Player() = default;` を `.cpp` に置いた理由）
- **指定初期化子**（`.Enable = TRUE` のように、メンバの名前を書いて初期化する書き方。C++20）

### 振り返り（作り直しの型）
- 図と実際のコードの違い：11/30 のクラス図には、カメラと光が入っていなかった。今回、GameObject の子として一覧に入れる形にした
- 4つの視点：① できないことをできるようにする。プレイヤーとステージが、カメラと光の下で画面に出るところまで

### 次
- 新しいチャット `MMDD_歩く・走る`：Player をキーで動かし、FollowCamera が追いかける。足元が画面の下で切れるので、カメラの距離と角度を決め直す（`FollowCamera.cpp` の `TODO:`）
- 後に回したこと
  - 床の白い四角（水たまりのような半透明の板が透けずに描かれているのだと思う。確かめていない）
  - 金属度を直す前のモデルは一時フォルダに控えただけ。残すなら外付けSSDへ
  - 企画シートの「やらないこと」に、まだ「キャラクターのアニメーション」が書いてある（日程には 12/5〜12/6 アニメがある）。どちらかに直す
  - 企画シートのスケジュールと作り直しの計画を、組み直した日程に直す
  - 前の日から残っていること：LF のファイルの直し方・`assets/` をコミットするか・`main.cpp` の空白だけの変更

---

# テンプレート（コピーして使う）

```markdown
## 2026-MM-DD（曜）タイトル

### やったこと
-

| コミット | 内容 |
|---|---|
| `xxxxxxx` |  |

### 詰まったこと・解決
-

### 判断と理由
<!-- 後から絶対に思い出せない。ここだけは必ず書く -->
<!-- 「なぜ他の方法ではなくこれを選んだか」 -->
-

### 理解できていなかったこと（要復習）
-

### 振り返り（作り直しの型）
- 図と実際のコードの違い：
- 4つの視点：

### 次
-
```
