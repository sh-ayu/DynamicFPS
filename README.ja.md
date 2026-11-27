# DynamicFPS for LeviLamina

[English README (README.md)](README.md)

**Minecraft: Bedrock Edition**（**LeviLamina Client 26.60.x**）向けのネイティブ C++20 クライアント Mod です。ウィンドウが非アクティブ・最小化・無操作になったときに FPS 上限とゲーム音量を自動で引き下げ、プレイ中の動作に影響を与えずにバックグラウンド時の GPU / CPU 負荷と消費電力を大幅に削減します。

Java 版 [**Dynamic FPS**](https://github.com/juliand665/Dynamic-FPS)（juliand665 & contributors、MIT）の動作を参考に、Bedrock 向けに新規実装しています。

---

## 対応環境

- **Minecraft: Bedrock Edition**: `1.26.60.5` (Windows x64)
- **LeviLamina Client**: `26.60.x`（LeviLamina `26.60.8` クライアント SDK でビルド、`26.60.9` で実機検証済み）
- **ModMenuBE**: 同梱の `modmenu.json` により日本語・英語の設定画面に対応（再起動不要で即時反映）
- **マルチプレイ対応**: 完全クライアントサイド動作。コマンド（`/dfps`, `/dynamicfps`, `.dfps`, `.dynamicfps`）はクライアント内で処理され、サーバーには送信されません。

---

## 実測負荷削減データ

**Intel Core i5-12400F**（12 スレッド）+ **AMD Radeon RX 7800 XT** 環境で、Minecraft Bedrock `1.26.60.05` のタイトル画面を 1 秒間隔・各 12 秒間計測した平均値です（最後に OFF へ戻して再現性も確認済み）。

| ウィンドウ状態 | DynamicFPS | GPU 3D 使用率 | CPU 使用率（1 コア換算） | CPU 使用率（システム全体） | 音量倍率 |
| --- | --- | ---: | ---: | ---: | ---: |
| **非アクティブ** | OFF（制限なし） | `63.2%` | `51.9%` | `4.33%` | `100%` |
| **非アクティブ** | **ON（10 FPS）** | **`6.6%`（-89.5%）** | **`6.3%`（-87.9%）** | **`0.52%`** | `25%` |
| **最小化** | OFF（制限なし） | `62.2%` | `50.3%` | `4.19%` | `100%` |
| **最小化** | **ON（1 FPS）** | **`0.7%`（-98.9%）** | **`1.7%`（-96.7%）** | **`0.14%`** | `0%` |

> バニラの Minecraft Bedrock はウィンドウを最小化しても GPU を約 62% 使い続けますが、DynamicFPS を有効にすると最小化時の GPU 使用率を 1% 未満まで抑えられます。
> なお、本 Mod はアクティブ時（プレイ中）の最大 FPS を引き上げるものではなく、バックグラウンド時の負荷・消費電力削減を目的としています（アクティブ時は既定で `fpsLimit: 0`＝ゲーム設定に従います）。

---

## 既定プロファイル

| 状態 | FPS 上限 | ゲーム音量 | 説明 |
| --- | ---: | ---: | --- |
| **アクティブ（focused）** | `0`（ゲーム設定に従う） | `100%` | ウィンドウがアクティブな通常プレイ時 |
| **ホバー（hovered）** | `60` | `100%` | 非アクティブだがマウスカーソルがウィンドウ上にあるとき |
| **非アクティブ（unfocused）** | `10` | `25%` | ウィンドウが背面にあるとき |
| **最小化（minimized）** | `1` | `0%` | ウィンドウが最小化または非表示のとき |
| **無操作（idle）** *(既定で無効)* | `10` | `100%` | アクティブ状態でキーボード・マウス入力が `300 秒` ないとき |

### 主な仕様
- **Windows 音量ミキサーへの相対適用**: 指定した割合は、Windows の音量ミキサーで設定している Minecraft 本来の音量に対して掛けられます（例：元音量が `10%` のとき `25%` なら `2.5%`）。下げている間にミキサーを手動調整した場合はその値が新しい基準となり、フォーカス復帰・無効化・ゲーム終了時に元の音量へ自動復元されます。
- **読み込み中はフルスピード**: `fullSpeedWhileLoading: true`（既定）により、ワールド参加やディメンション移動のロード画面中は FPS 制限を一時解除します。
- **自動ホットリロード**: `mods/DynamicFPS/config/config.json` を ModMenuBE やエディタで変更すると、約 0.5 秒以内に再起動なしで反映されます。
- **更新ループ制限の挙動**: FPS 制限はクライアントの更新ループ（`MinecraftGame::$update`）に適用されるため、極端に低い上限ではその状態の間だけクライアント側の描画・入力更新間隔も長くなります。

---

## 導入方法

### Lip（LeviMC）から導入
```bash
lip install github.com/sh-ayu/DynamicFPS
```

### 手動導入
1. Minecraft Bedrock `1.26.60.5` 用の **LeviLamina Client**（`26.60.x`）を導入します（LeviLauncher 等）。
2. GitHub Releases から `DynamicFPS-client-windows-x64.zip` をダウンロードします。
3. 中身の `DynamicFPS` フォルダをインスタンスの `mods/` 配下へ展開します：
   ```text
   <インスタンス>/mods/DynamicFPS/
     ├── DynamicFPS.dll
     ├── manifest.json
     ├── modmenu.json
     └── LICENSE
   ```
4. Minecraft を起動すると、初回起動時に `mods/DynamicFPS/config/config.json` が自動生成されます。

---

## 使い方

### クライアントコマンド
`/` と `.` のどちらのプレフィックスでも使えます（`/dfps`, `/dynamicfps`, `.dfps`, `.dynamicfps`）。すべてクライアント内で完結し、マルチサーバーへは送信されません。

| コマンド | 動作 |
| --- | --- |
| `/dfps` または `/dfps status` | 現在の状態、FPS 上限、音量割合を表示 |
| `/dfps on` / `/dfps off` | 実行中セッションの有効 / 無効を一時切り替え |
| `/dfps toggle` | 実行中セッションの有効 / 無効をトグル |
| `/dfps reload` | `config.json` を再読み込みし、一時切り替えを解除 |
| `/dfps help` | コマンド一覧をローカルチャットに表示 |

### 切り替えホットキー
`config.json` または ModMenuBE の `toggleKey` にキーを設定すると、ゲームがアクティブなときにショートカットで ON / OFF を切り替えられます（例: `"F12"`, `"Ctrl+Shift+D"`, `"Alt+F8"`, 未割り当ては `"none"`）。

### 設定ファイル（`mods/DynamicFPS/config/config.json`）
```json
{
    "version": 1,
    "enabled": true,
    "toggleKey": "none",
    "fullSpeedWhileLoading": true,
    "showToggleMessages": true,
    "focused":   { "fpsLimit": 0,  "volumePercent": 100 },
    "hovered":   { "fpsLimit": 60, "volumePercent": 100 },
    "unfocused": { "fpsLimit": 10, "volumePercent": 25 },
    "minimized": { "fpsLimit": 1,  "volumePercent": 0 },
    "idle": {
        "enabled": false,
        "timeoutSeconds": 300,
        "profile": { "fpsLimit": 10, "volumePercent": 100 }
    }
}
```
- `fpsLimit`: `0` は制限なし（ゲーム設定に従う）。それ以外は `1`〜`1000` にクランプされます。
- `volumePercent`: `0`〜`100`（通常の Minecraft 音量に対する割合）。
- `idle.timeoutSeconds`: `10`〜`86400` 秒の範囲にクランプされます。

---

## ソースからのビルド＆テスト

### 必要環境
- Windows x64、[xmake](https://xmake.io/) 3.0+、LLVM `clang-cl`、Visual Studio Build Tools (MSVC)

### ビルド＆コア単体テスト
```powershell
xmake f -m release -y
xmake build DynamicFPS
xmake build dynamicfps_tests
xmake run dynamicfps_tests
```
ビルド成果物は `bin/DynamicFPS/` に生成されます。

LeviLamina なしでコア単体テストだけを実行する場合：
```powershell
xmake f -m release --with_mod=n -y
xmake build dynamicfps_tests
xmake run dynamicfps_tests
```

---

## クレジット＆ライセンス

- **参考 Mod・アイコン**: Java 版 [juliand665/Dynamic-FPS](https://github.com/juliand665/Dynamic-FPS)（Julian Dunskus / juliand665 & Contributors、MIT License）。Mod アイコン（`assets/icon.png`）は MIT ライセンスに基づき原作リポジトリから利用しています。
- **ライセンス**: **MIT License** の下で公開されます。詳細は [LICENSE](LICENSE) をご覧ください。
