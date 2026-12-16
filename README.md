# Away So Much (ASM)：用真正的 x86 組合語言寫機器人

[![CI](https://github.com/PeanutGT/Away-So-Much-ASM/actions/workflows/ci.yml/badge.svg)](https://github.com/PeanutGT/Away-So-Much-ASM/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/PeanutGT/Away-So-Much-ASM?include_prereleases)](https://github.com/PeanutGT/Away-So-Much-ASM/releases)

組合語言（x86 MASM）小組期末專案。玩家用 **真的 MASM 語法**（16 位元暫存器）排積木，控制機器人在電腦內部的地圖裡走到 CPU 插槽。
執行玩家程式的 **虛擬 CPU、組譯器、世界規則、過關判定全部用 MASM 寫**（Win32、Irvine32，跟課本第 7 版一樣），
C++ + raylib 只負責畫畫面、讀鍵盤滑鼠、讀寫檔案。

設計細節見組內的「組語解謎遊戲 — 遊戲設計架構」文件；這份 README 說明 **程式怎麼組織、怎麼建置、誰該改哪裡**。

> **目前是 beta：** 5 個系列、55 關，有世界地圖、補間移動、8-bit 音效和 I/O 紙帶。
> 架構是規則寫在組語、C++ 負責畫面、CoreTest 自動測試；關卡、說明文字、畫面都還會繼續調整。分工見 [docs/分工.md](docs/分工.md)。

| 可以直接改 | 改之前先在群組講 | 建議保留 |
|---|---|---|
| 所有關卡（包括第 1 關）、地圖、說明文字、提示、星等門檻 | 契約：`asm/core.inc` ⇔ `src/shared.h`（兩邊要一起改） | 規則全部寫在組語、C++ 只負責畫面和輸入 |
| 關卡數量、每關教哪個指令、新手教學流程 | 關卡檔格式（`src/level.cpp` 要跟著改） | `CoreTest` 自動測試 |
| 畫面配置、配色、美術、音效、按鍵 | 執行規則（一塊積木 = 1 時脈、記憶體大小、地圖大小） | 每關都有參考解答（`solutions/`） |

---

## 目前進度（beta）

| 項目 | 狀態 |
|---|---|
| 組語核心：組譯器、CPU 主迴圈、MOV / ADD…XOR / 位移旋轉 / JMP / Jcc / LOOP / PUSH / POP / CALL / RET | ✅ 可用（另外 MUL、DIV 也做好了），`tests/cpu_test.asm` 25 項、`tests/cpu_test2.asm` 14 項（XCHG、字串指令）、`tests/cpu_test3.asm` 21 項（有號乘除、MOVZX/MOVSX、LEA、PUSHA/PUSHF、`ret n`、跳躍表；`build.ps1` 每次都會跑） |
| 機器人內建程序 11 個（`BI_COUNT`）：Forward、TurnLeft、TurnRight、Scan、Pick、Drop、ReadInt、WriteInt、Battery、ReadLock、Unlock | ✅ 11 個都可用 |
| 錯誤：Collision、Stack Fault、Invalid Memory、Timeout、Wrong Output… | ✅ 會停在出錯的那塊積木 |
| 星等判定 | ✅ |
| 圖形介面：標題、選關、地圖、程式區、暫存器 / 旗標、記憶體、Run / Step / Step Back / 中斷點 | ✅ 可以玩 |
| 程式區：直接打 MASM 的文字編輯器（語法上色、復原、自動存檔） | ✅ |
| 關卡：55 關、5 個系列（main 8、user 9、dev 18、earth 15，加上隱藏的 you 5 關，終章 Fetch Decode Execute） | ✅ 全部有地圖、提示和參考解答，`--all` 55 / 55 過關 |
| 補間移動、8-bit 音效、出錯和過關演出、I/O 紙帶 | ✅ |
| 資料流動畫（ReadInt / WriteInt / PUSH / POP）、跳躍箭頭和旗標標註（下一塊是 Jcc 時框出它看的旗標，寫「jump / no jump」）、各系列循環配樂（F3 一起關） | ✅ |
| 拖拉積木模式、中文字型 | ⏳ 見下面「待辦」 |

`build.ps1` 跑完會印出每關參考解答的結果，那就是目前的進度表。

---

## 建置與執行

需要：**Visual Studio 2022 或 2026**（或只裝 Build Tools），安裝「使用 C++ 的桌面開發」（裡面就有 MASM `ml.exe`）。
專案用的是這台電腦 Visual Studio 的預設工具組（VS 2022 = v143、VS 2026 = v145），不用另外設定。
raylib 已經放在專案裡（`third_party/raylib`），不用另外裝。

**Irvine32 已經放在 repo 的 `irvine\` 資料夾**，clone 下來就能建置。
建置時依序找下面幾個地方，找不到會直接說找不到 Irvine32：

1. 專案裡的 `irvine\` 資料夾（repo 附的）
2. 環境變數 `IRVINE` 指到的資料夾（想用自己的版本時；設完重開 Visual Studio）：
   ```powershell
   setx IRVINE D:\你的路徑\Irvine
   ```
3. 放在 `C:\Irvine`（不用任何設定）

### 用 Visual Studio
1. 打開 `AwaySoMuch.sln`
2. 上方選 **Debug / x86**（只能 x86：Irvine32 是 32 位元）
3. 方案總管：`AwaySoMuch` 是遊戲、`CoreTest` 是不開視窗的組語核心測試
4. F5 執行

### 用命令列
```powershell
.\build.ps1              # 建置整個方案，然後跑 CPU 測試、CoreTest --check、CoreTest --all（任何一項沒過就回傳失敗）
.\build.ps1 -Release     # Release 版（沒有主控台視窗）
.\build.ps1 -NoTest      # 只建置
.\scripts\package.ps1 -Version AwaySoMuch-beta.v.2   # 把 Release 版打包成 dist\AwaySoMuch-beta.v.2.zip（要先 .\build.ps1 -Release）
```

### CI / CD（GitHub Actions）

| Workflow | 什麼時候跑 | 做什麼 |
|---|---|---|
| [`ci.yml`](.github/workflows/ci.yml) | push 到 `main`、每個 PR | Debug 和 Release 都跑一次 `build.ps1`（建置 + 全部測試）；Release 另外印 `--curve` 報表，並把打包好的 zip 放在該次執行的 Artifacts，可以直接下載試玩 |
| [`release.yml`](.github/workflows/release.yml) | 推 `AwaySoMuch-*` tag | 建置、跑全部測試、打包，建立 GitHub Release（tag 有 `alpha` → Pre-release，其他 → Latest）。說明用 `docs/release-notes/<tag>.md` |

發布新版的步驟見 [docs/release-notes/README.md](docs/release-notes/README.md)。PR 的 CI 沒過就先不要合併。

### CoreTest（改組語之後一定要跑）
```powershell
.\bin\Debug\CoreTest.exe --all                              # 跑每一關的參考解答（最後印每個系列的結果）
.\bin\Debug\CoreTest.exe M5 solutions\main\follow-wall.asm -v # 跑一個程式（關卡寫 id 或編號：main/follow-wall、M5），-v 每一步印 CPU 狀態
.\bin\Debug\CoreTest.exe --progress                          # 印出 saves/progress.txt 的紀錄（舊格式會先轉換）
.\bin\Debug\CoreTest.exe tests\cpu_test.txt tests\cpu_test.asm   # CPU 語意測試
.\bin\Debug\CoreTest.exe tests\cpu_test2.txt tests\cpu_test2.asm # XCHG、字串指令（REP）測試
.\bin\Debug\CoreTest.exe tests\cpu_test3.txt tests\cpu_test3.asm # Stage 4 指令測試
.\bin\Debug\CoreTest.exe tests\big_map.txt tests\big_map.asm     # 大地圖（24 × 14）測試
.\bin\Debug\CoreTest.exe --check                            # 每關 new: 的指令都有說明，範例組譯得過、只用那關開放的指令；
                                                            # 每個關卡檔都在 series.txt、每關都有參考解答
.\bin\Debug\CoreTest.exe --curve                            # 學習曲線報表：每關新開放幾件事、解答有沒有用到、積木數跟前一關比（只是警告）
.\bin\Debug\CoreTest.exe --board saves\class.txt            # 離線班級排行榜：每行 <名字> <成績碼>，每關排名 + 總排行（星星 + 徽章）
.\bin\Debug\CoreTest.exe --code dev/adder 16 81 3            # 做一個成績碼（測試用）
```
**push 之前請確認 `--all` 的結果沒有變差。**

### 截圖模式（寫報告、檢查畫面用）
```powershell
.\bin\Debug\AwaySoMuch.exe --shot shot.png M5:40    # M5（main/follow-wall）、載入參考解答、執行 40 步後截圖
.\bin\Debug\AwaySoMuch.exe --shot shot.png dev/adder:end   # 關卡也可以寫 id；執行到結束（會出現結算視窗）
.\bin\Debug\AwaySoMuch.exe --shot shot.png map      # 世界地圖（照目前進度）；map:new = 新存檔、map:all = 全部破完、
                                                 # map:zoom = 全部破完並縮小、map:D2 = CodeBot 站在 D2；select:menu = 拉出側邊欄；title = 標題畫面
.\bin\Debug\AwaySoMuch.exe --shot shot.png D4:intro:2  # D4 的關卡簡報，選第 3 個新指令（其他截圖不會開簡報）
.\bin\Debug\AwaySoMuch.exe --shot shot.png skills     # 技能樹（照目前進度；skills:all = 假裝全部破完）
.\bin\Debug\AwaySoMuch.exe --shot shot.png M3 --type "j"   # 打字後截補全清單（\t = Tab：清單開著就補完）
.\bin\Debug\AwaySoMuch.exe --shot shot.png D1:skills   # 從 D1 打開技能樹（D1:skills:detail = 打開說明）
.\bin\Debug\AwaySoMuch.exe --shot shot.png series:dev # dev 的系列標題過場（停在標題打完的樣子）
.\bin\Debug\AwaySoMuch.exe --shot shot.png ending:dev # dev 的破關台詞（不管有沒有破完）；opening = 開場台詞
.\bin\Debug\AwaySoMuch.exe --shot shot.png D1:30 --zoom 2 # D1 執行 30 步，地圖以機器人為中心放大 2 倍
.\bin\Debug\AwaySoMuch.exe --shot shot.png M1:end --type "call Forward\ncall Forward"
.\bin\Debug\AwaySoMuch.exe --shot shot.png M5:end --fx 0.6   # 過關 / 出錯演出停在第 0.6 秒（M6:4 --fx 0.12 = 第 4 步的補間）
.\bin\Debug\AwaySoMuch.exe --shot shot.png M3:15 --size 1600x1000   # 用別的視窗大小截圖（測縮放）
                                                 # 從預設程式開始模擬打字（\n = Enter、\b = Backspace）再執行
```
截圖模式不會寫入存檔。舊的數字編號（`6` = `dev/adder`）也還能用。

### 為什麼不用 VS 內建的 MASM 建置自訂？
有些電腦開了「Beta：使用 Unicode UTF-8 提供全球語言支援」，VS 的 MASM 工具會產生帶 BOM 的暫存批次檔，
出現 `'﻿ml.exe' 不是內部或外部命令`。所以兩個專案都改用 **自訂建置工具直接呼叫 `ml.exe`**
（跟上課 lab 的設定一樣），設定集中在 `build/common.props`。新增 `.asm` 時用下面的方法加進專案，
**不要** 開「建置相依性 → 建置自訂 → masm」。

---

## 操作

| 按鍵 | 功能 |
|---|---|
| **世界地圖**（選關畫面） | 方向鍵 / WASD 沿銅線走到下一個節點、點節點自動走過去（再點一次 = 進關）、Enter 進關、I 重看這個系列的過場、M 縮小看全圖、Esc 回標題 |
| F5 | Run / Pause |
| F10 | Step（執行一塊積木） |
| F9 | Step Back（倒退一步） |
| F4 | Reset |
| F1 | 顯示下一個提示 |
| F3 | 音效開 / 關（側邊欄也有；記在 `saves/settings.txt`） |
| F7 | 幽靈開 / 關：最快那次過關的路線，執行時用半透明機器人跟著同一塊走（`saves/<id>.ghost<地圖>`） |
| 結算視窗 Copy Code / C | 把成績碼（`ASM1:<關卡>:<積木>:<時脈>:<星星>:<徽章>:<檢查碼>`）複製到剪貼簿，交給老師或貼到班級成績檔 |
| Enter / Esc / 點一下 | 過關、出錯的演出還在播時：跳過，直接看結算視窗 |
| 選關畫面左上角三條槓 / Tab | 側邊欄（從左邊滑出來）：Daily Challenge、Custom Levels、Skill Tree、Sound、回標題畫面。之後要加的功能都放這裡（`main.cpp` 的 `SIDE_ITEMS` 加一行） |
| F2 / Skills 按鈕 | 技能樹：所有指令排成一棵樹。選關畫面打開 = 學過的點亮；關卡裡打開 = 這關能用的點亮、NEW = 這關新開放。Enter 看完整說明和範例。上方分頁（Tab 切換）還有 Registers、Flags、Syntax、Tiles（`call Scan` 回傳的格子號碼） |
| Ctrl+F2 | 程式區游標停在一個字上：直接打開它的說明（指令、暫存器、旗標、`DUP` / `offset` 這類語法） |
| Intro 按鈕 | 再打開關卡簡報（進關卡時會自動打開：任務說明 + 這關新開放的指令和範例；↑↓ 換指令、Enter 開始） |
| F6 | 重新讀程式檔（放棄還沒存的修改；可以 Ctrl+Z 回來） |
| F8 | 載入參考解答 `solutions/<系列>/<名稱>.asm`（demo 用） |
| Alt+Enter | 全螢幕 / 回到視窗。視窗也可以拖邊框改大小，畫面會等比例縮放（多的地方補黑邊） |
| F11 | 在主控台印出 CPU 狀態（組語的 `Core_DumpState`，用 Irvine32 輸出） |
| F12 | 選關畫面：解鎖全部關卡（開發用） |
| 點程式區最左邊 | 設 / 取消中斷點 |
| **程式區** | 直接打字。Enter 換行（自動縮排）、Tab / Shift+Tab 縮排、方向鍵、Home / End、PageUp / PageDown、點滑鼠放游標 |
| 自動補全 | 打一個字的開頭就跳出候選清單（只列這關能用的）：**Tab** 補完、↑↓ 選、Esc 關掉、Enter 照常換行、點一項也能補完。補完可以 Ctrl+Z 復原 |
| Ctrl+Z / Ctrl+Y | 復原 / 重做 |
| Ctrl+S | 存檔（停止打字 2 秒、按 Run / Step、離開關卡、關視窗也都會自動存到 `saves/<系列>/<名稱>.asm`） |
| Ctrl+C / Ctrl+X / Ctrl+V | 複製整行 / 剪下整行 / 貼上（可以貼好幾行） |
| 滑鼠停在地圖格子上 | 顯示座標和格子代碼（跟 `call Scan` 回傳的值一樣） |
| 地圖上滾輪 | 以游標為中心縮放（最大到一格 96 px）。放大時右上角顯示倍率和 **FIT** 按鈕 |
| 地圖上按住左鍵 / 中鍵 / 右鍵拖曳 | 平移（左鍵要移動超過 4 px 才算拖曳）。手動平移後鏡頭不再跟著機器人 |
| 雙擊地圖 / FIT | 回到整張地圖、鏡頭重新跟著機器人。進關卡和 Reset（F4）也會回到整張地圖 |
| Esc | 回上一頁 |
| 過場（系列標題、破關台詞、開場） | 任意鍵或點滑鼠跳過；不按的話台詞顯示夠久會自己關掉 |

---

## 資料夾

```
AwaySoMuch.sln            方案（AwaySoMuch + CoreTest）
AwaySoMuch.vcxproj        遊戲：asm/*.asm + src/ 的圖形介面
CoreTest.vcxproj       測試：asm/*.asm + src/coretest.cpp（不開視窗）
build/common.props     兩個專案共用的編譯設定（ml.exe 參數、/utf-8、/SAFESEH:NO…）
build.ps1              命令列建置 + 測試（CI 也跑這個）
build.bat              同上，給習慣命令提示字元的人（build.bat run = 建置後開遊戲）
scripts/package.ps1    把 Release 版打包成發布用的 zip（放在 dist/，不進版控）
.github/workflows/     CI（ci.yml：建置 + 測試）、CD（release.yml：推 tag 自動發布）
docs/                  企劃（plan.md）、分工、故事、各種計畫、報告資料
  release-notes/       每個版本的 Release 說明（檔名 = tag）

asm/                   ★ 組語核心（遊戲規則全部在這裡）
  core.inc             常數、STRUCT、PROTO、巨集 —— 跟 src/shared.h 是同一份契約
  state.asm            全域資料（g_state、g_level、g_code…）、Core_Reset
  assemble.asm         Core_Assemble：配置 .data、解析標籤和變數、檢查運算元合不合法
  cpu.asm              Core_Step：取指令 → 跳到 Exec_xxx；運算元讀寫、堆疊
  exec_data.asm        MOV、MOVZX、MOVSX、XCHG、LEA、字串指令、CLD、STD
  exec_alu.asm         算術、邏輯、位移、旋轉、乘除
  exec_flow.asm        JMP、Jcc、LOOP、CALL、RET、PUSH、POP、EXIT
  robot.asm            call Forward / Scan / Pick… 機器人程序
  world.asm            地圖格子效果、病毒、輸送帶（World_Tick）
  goal.asm             過關判定、星等
  debug.asm            Core_DumpState（F11）

src/                   C++ 外殼（不做任何規則判定）
  shared.h             core.inc 的 C++ 版
  program.h/.cpp       程式文字 ↔ 積木 ↔ Insn；呼叫 Core_Assemble
  level.h/.cpp         讀關卡檔、開放的指令、進度存檔
  main.cpp             主迴圈、畫面切換、Run / Step / Step Back
  render.cpp           地圖、暫存器、記憶體面板
  editor.cpp           程式區：文字編輯器、中斷點、執行位置（之後可以加積木模式）
  briefing.cpp         關卡簡報：進關卡時顯示任務說明、新指令和範例
  skilltree.cpp        技能樹：所有指令排成一棵樹，學過的點亮（F2）
  cutscene.cpp         過場：系列標題（intro:）、系列破關（ending:）、開場台詞
  effects.cpp          補間移動、音效（啟動時用方波算出來，沒有音檔）、出錯和過關演出
  complete.cpp         程式區的 Tab 自動補全
  reference.h/.cpp     讀 levels/reference.txt（指令說明；CoreTest 也用）
  ui.h                 配色（含系列主題 SetTheme / ResetTheme）、按鈕、面板
  names.cpp            錯誤名稱、格子名稱、契約檢查
  coretest.cpp         CoreTest 主程式

levels/                關卡檔（格式見 levels/README.md）、reference.txt（每個指令的說明和範例）、skilltree.txt（技能樹的排法）
solutions/             每關的參考解答（星等目標就是用它的積木數和時脈數）
tests/                 cpu_test（CPU 語意）、cpu_test2（XCHG、字串指令）、cpu_test3（Stage 4 指令）、big_map（大地圖）
  baseline/levels/     關卡檔的基準：--check 比對玩法區有沒有被改到
irvine/                Irvine32（課本附的函式庫）
third_party/raylib/    raylib 6.2（win32、msvc，zlib 授權）
saves/                 玩家進度和程式（執行時產生，不進版控）
```

---

## 架構：C++ 和組語怎麼合作

```
 C++ (raylib)                                   MASM (Irvine32)
 ────────────                                   ───────────────
 讀 levels/series.txt 和 levels/<系列>/*.txt ──► g_level ──►
 程式文字 → BuildProgram ──► g_code / g_vars ──► Core_Assemble   檢查、配置 .data、解析標籤
                                                Core_Reset      地圖、機器人、記憶體歸零
 每一幀（Run 中）        ─────────────────────► Core_Step       執行一塊積木 + 世界前進一個時脈
 畫面  ◄──────────────── g_state ◄─────────────                 暫存器、旗標、地圖、記憶體、錯誤
 Step Back = 把上一步之前存的 g_state 整份蓋回去
```

- **契約**：`asm/core.inc` 和 `src/shared.h` 定義同樣的常數和 STRUCT（`#pragma pack(1)`）。
  改一邊就要改另一邊。啟動時 C++ 會比對組語匯出的 `g_layout`（各 STRUCT 的大小），不一致就在標題畫面顯示 STARTUP ERROR。
- **積木就是一行 MASM 原始碼**。`program.cpp` 負責把文字切成 opcode 和運算元，
  真正的檢查（大小對不對、定址合不合法、標籤存不存在）在組語的 `Core_Assemble`。
- **一塊積木 = 一個時脈**。標籤、`PROC`、`ENDP` 不算時脈。執行到最後一塊之後就當作 `exit`。
- **虛擬記憶體 1024 bytes**：`.data` 從位址 0 開始放，堆疊從 0400h 往下長。
- **地圖每關自己的大小，最大 32 × 20**（一開始固定 16 × 10；關卡檔畫幾行、每行幾個字就多大）。
  每格一個 byte：低 4 位元是種類（跟設計文件的代碼表一樣），高 4 位元是參數（輸送帶方向、門的顏色、傳送門配對）。
  病毒是實體（`g_state.enemies`），不是格子；只有 `call Scan` 看到病毒時回傳 15。

### 組語核心的寫法慣例

- 每個 `.asm` 只要 `INCLUDE core.inc`（裡面會 INCLUDE Irvine32.inc）。檔案存 **UTF-8**。
- **`Exec_xxx` 程序**：進來時 `EBX = 目前這塊積木的 Insn*`，**不可以改 EBX**，其他暫存器隨便用。
  運算元用 `Cpu_Read` / `Cpu_Write` / `Cpu_Fetch2` / `Cpu_WriteDst` 讀寫，不要自己算位址。
- **錯誤**：任何地方 `RAISE FAULT_xxx` 就好，會直接結束這一步（像 C 的 longjmp），不用一層一層回傳。
  還沒做的指令用 `NOT_IMPLEMENTED`，畫面會顯示 *Not Implemented Yet*。
- **旗標由真的 CPU 算**：`LOAD_VFLAGS` 把虛擬 FLAGS 載進真的 EFLAGS → 執行真的指令（16 或 8 位元）→
  `SAVE_VFLAGS` 存回去。這樣 CF / OF / SF / ZF 保證跟真的 x86 一模一樣，不用自己推導。範例見 `exec_alu.asm` 的 `ALU2` 巨集。
- 機器人程序叫 `Bot_Xxx`（Irvine32 已經有 `ReadInt` / `WriteInt`，名稱會撞）。
- 跳躍表（`opTable`、`botTable`）旁邊有 `.ERRNZ` 檢查長度，新增 opcode 時漏改會直接組譯失敗。

### 新增一個 `.asm` 檔
兩個 vcxproj 都要加一行（`AwaySoMuch.vcxproj`、`CoreTest.vcxproj`）：
```xml
<CustomBuild Include="asm\新檔名.asm" />
```

---

## 設計文件和程式檔案對照（對應設計文件的函式分工表）

| 設計文件 | 檔案 | 狀態 |
|---|---|---|
| Assemble | `asm/assemble.asm` | ✅ |
| Step（CPU） | `asm/cpu.asm`、`asm/exec_*.asm` | ⏳ 部分指令 TODO |
| Forward / Turn / Scan / Pick / Drop / ReadInt / WriteInt / Battery | `asm/robot.asm` | ✅ |
| ReadLock / Unlock | `asm/robot.asm` | ✅ |
| TickWorld | `asm/world.asm` | ✅ 冰面、傳送門、開關、病毒、輸送帶 |
| CheckGoal / CalcStars | `asm/goal.asm` | ✅ |
| DrawMap / DrawPanels | `src/render.cpp` | ✅ 基本版 |
| HandleInput / BlockEditor | `src/editor.cpp`、`src/main.cpp` | ✅ 文字編輯器 / ⏳ 拖拉積木模式 |
| LoadLevel / SaveProgress | `src/level.cpp` | ✅ |
| 主迴圈 | `src/main.cpp` | ✅ |
| 音效、補間、演出 | `src/effects.cpp` | ✅ |

---

## 待辦（每一項都有 TODO 註解在程式裡，搜尋 `TODO` 就找得到）

### 組語：CPU 指令
| 指令 | 檔案 | 哪一關需要 |
|---|---|---|
| `IDIV` `IMUL` `CBW` `CWD`（`DIV` `MUL` 已完成） | `exec_alu.asm` | ✅ D14 signed-average、D15 byte-sensors |
| `MOVZX` `MOVSX` `LEA` | `exec_data.asm` | ✅ D15 byte-sensors、D16 dispatcher |
| `PUSHA` `POPA` `PUSHF` `POPF`、`RET n`、`jmp`/`call` 暫存器或記憶體 | `exec_flow.asm` | ✅ E8 call-frame（`PUSHF` `POPF` 只有 `cpu_test3`） |
| `IRET` 和計時中斷（關卡 `irq:`） | `exec_flow.asm`（`Cpu_CheckIrq`） | ✅ Y3 timer-irq |
| `goal: mem`、記憶體映射的門（`[0380h]`） | `goal.asm`、`world.asm`（`World_SyncMMIO`） | ✅ U11 memory-dump、U12 mapped-door |

DIV / IDIV 要先檢查除以 0 和商太大，自己 `RAISE FAULT_DIVIDE_ERROR`，**不能** 讓真的 CPU 觸發例外。

### 組語：世界和機器人
冰面、傳送門、開關、病毒、輸送帶都做好了（`world.asm`），規則寫在檔案開頭的註解。

### 關卡
- 新關卡照 [levels/README.md](levels/README.md) 的流程做，在 `solutions/` 放參考解答，讓 `CoreTest --all` 檢查得到。

### 重玩（issue #33）
- **挑戰徽章** `badge:`：三顆星以外的目標（積木數、時脈數、不用某個指令）。`CoreTest --all` 檢查每個徽章拿得到（參考解答或 `solutions/<id>.badge.asm`）。
- **幽靈回放**：最快那次過關的路線（F7 開關）。
- **成績碼和班級排行榜**：結算視窗 Copy Code；老師把大家的碼收進 `saves/class.txt`，`CoreTest --board` 排名，結算視窗也畫出全班積木數的分布和自己的名次。
- **每日挑戰**：每天從破過的關卡抽一關，三顆星就算完成，記連續天數（世界地圖左上角、側邊欄）。
- **中文介面**：側邊選單 → Language 切換英文 / 中文（存在 `saves/settings.txt`）。字型用 Windows 內建的 Noto Sans TC（`C:/Windows/Fonts/NotoSansTC-VF.ttf`），想換成像素中文字型就放 `assets/fonts/zh.ttf`；都找不到就只有英文。翻譯表是 `assets/lang/zh-TW.txt`，一行一句 `English => 中文`（整句比對，畫面上的英文要一模一樣）。新關卡的 `title:` 和 `text:` 要加翻譯，`--check` 會檢查。提示和指令說明目前還是英文。
- **自訂關卡**：放進 `levels/custom/` 就能玩，也可以在遊戲裡用關卡編輯器做（Custom Levels → New Level / Edit，`src/leveledit.cpp`），見 [levels/custom/README.md](levels/custom/README.md)。

### C++ 介面
- **拖拉積木模式**（`editor.cpp` 開頭有詳細 TODO）：指令清單、拖拉、點運算元切換、標籤下拉選單、`.data` 積木。
  現在程式區已經是可以直接打字的文字編輯器，建議保留它當「進階模式」；積木模式只要改 `a.src` 的某一行就好。
  文字編輯器還沒有：選取範圍（目前複製 / 剪下都是整行）、搜尋。
- **中文字型**：raylib 預設字型只有 ASCII，中文會變成 `?`（解答檔裡的中文註解就是這樣）。
  要用 `LoadFontEx` 載入 TTF（例如 `C:\Windows\Fonts\kaiu.ttf`，或附一個開放授權的像素中文字型），
  並把要用到的字（關卡文字、提示）的 codepoint 傳進去。`.ttc`（微軟正黑體）raylib 讀不了。
- **配樂**：各系列的循環 BGM（音效已經有了，在 `effects.cpp`）。
- 格子美術（`render.cpp` 的 `DrawTile`）目前是程式畫的簡單圖形，可以換成圖片。

---

## 設計決定（請組員 review）

寫骨架時有些地方設計文件沒寫到、或需要調整，下面是當時的決定和原因。覺得不對就在群組提出來，大部分都只要改一兩個地方。

| # | 決定 | 原因 | 想改的話 |
|---|---|---|---|
| 1 | 地圖 **每關自己的大小，最大 32 × 20**（一開始固定 16 × 10）。陣列照最大容量開，位址 = `y * MAP_STRIDE + x`，實際寬高在 `g_level.mapW / mapH` | 關卡改寫計畫要讓每關有自己的畫布；容量固定就不用動態配置，組語改動最小 | `core.inc` / `shared.h` 的 `MAP_MAX_W` `MAP_MAX_H` |
| 2 | 每格 **1 byte**：低 4 位元是種類，高 4 位元是參數 | 整張地圖就是一個 160 byte 的陣列；`and al, 0Fh` 就拿到種類；`call Scan` 直接回傳種類，跟文件的代碼表一致 | — |
| 3 | 病毒是 **實體**（最多 8 隻），不是格子 | 病毒會移動，放在格子裡會把底下的格子蓋掉；`call Scan` 看到病毒回傳 15 | `world.asm` |
| 4 | **旗標用真的 CPU 算**（`LOAD_VFLAGS` → 真的指令 → `SAVE_VFLAGS`） | CF / OF / SF / ZF 保證跟真的 x86 一樣，程式也短；報告可以講 | — |
| 5 | 錯誤用 `RAISE` **直接跳出這一步**（像 longjmp） | `Exec_` 程序不用每呼叫一次就檢查錯誤 | — |
| 6 | **一塊積木 = 1 時脈**；標籤、`PROC`、`ENDP` 是 0；跑完最後一塊 = `exit` | 跟文件的「時脈」規則一致，又不用玩家一定要寫 `exit` | `cpu.asm` |
| 7 | 虛擬記憶體 **1024 bytes**：`.data` 從 0 開始、堆疊從 0400h 往下、`.data` 最多用到 960 | 記憶體視窗翻幾頁就看完；`.data` 太大或堆疊撞到 `.data` 都會變成 Stack Fault，教學效果好 | `core.inc` 的 `MEM_SIZE` `STACK_RESERVE` |
| 8 | **積木 = 一行 MASM 原始碼**；C++ 切字，組語 `Core_Assemble` 檢查和配置 | 存檔就是 `.asm`，可以直接拿去跟真的 MASM 對照；積木編輯器不用懂 opcode 編碼 | — |
| 9 | Step Back 存 **整份 GameState**（每步 2384 bytes，最多 2 萬步 ≈ 48 MB） | 最簡單、不可能還原錯 | `main.cpp` 的 `HISTORY_MAX` |
| 10 | 機器人程序在組語裡叫 **`Bot_Xxx`** | Irvine32 已經有 `ReadInt` / `WriteInt`，同名會衝突；玩家看到的還是 `call ReadInt` | — |
| 11 | **星等門檻 = 參考解答的積木數和時脈數** | 有依據，而且 `CoreTest --all` 會自動檢查解答拿不拿得到三星 | 各關 `stars:` |
| 12 | 第 2 關 `maxblocks: 6` | 不限制的話玩家寫 15 個 `call Forward` 也能過，學不到 LOOP | `levels/main/long-bus.txt` |
| 13 | 建置用 **自訂建置工具呼叫 `ml.exe`**，不用 VS 的 MASM 建置自訂 | 系統開了 UTF-8 語言設定時，VS 的 MASM 工具會失敗（見「建置與執行」） | `build/common.props` |
| 14 | C++ 全部用 **`/MD`**、連結加 **`/SAFESEH:NO`**、只有 **x86** | raylib 官方 lib 是 `/MD`；Irvine32.lib 沒有 SAFESEH 資訊；Irvine32 是 32 位元 | `build/common.props` |
| 15 | raylib 6.2 的 **lib 直接放進專案**（`third_party/raylib`） | 組員 clone 下來就能建置，不用另外裝 | — |
| 16 | 遊戲裡的文字 **先用英文** | raylib 預設字型沒有中文（見「待辦」的中文字型） | 做完中文字型後改關卡檔的 `text` / `hint` |
| 17 | 程式區先做成 **直接打 MASM 的文字編輯器**，拖拉積木之後再加 | 馬上可以玩、可以測；玩家寫的就是真的 MASM，跟課本一致。一行 = 一塊積木，所以之後的積木模式可以直接沿用 | `editor.cpp` |
| 18 | Debug 版有主控台視窗、Release 沒有 | Debug 要看 F11 印出的 CPU 狀態（Irvine32 輸出）；demo 用 Release 比較乾淨 | `AwaySoMuch.vcxproj` |
| 19 | 保留開發用按鍵：F8 載入解答、F12 解鎖全部關卡 | demo 時可以直接示範；正式交件前可以決定要不要拿掉 | `main.cpp` |
| 20 | Irvine32 **放在 repo 的 `irvine/`**，也可以用環境變數 `IRVINE` 或 `C:\Irvine` | clone 下來就能建置；`C:\Irvine` 跟原本 `build.bat` 的預設一樣 | `build/common.props` 的 `IrvineDir` |
| 21 | 程式 **自動存檔**（停止打字 2 秒、Run / Step、離開關卡、關視窗） | 不會因為忘記存檔弄丟程式；F8 載入解答也可以 Ctrl+Z 回到自己的程式 | `editor.cpp` 的 `AUTOSAVE_DELAY` |
| 22 | **每次進關卡都打開關卡簡報**：任務說明 + 這關 `new:` 的指令，每個都有用法、說明、範例 | 玩家不知道有哪些指令可以用；頂端的任務說明太長會被截掉。範例用別的情境示範，不直接寫出那關的解法 | `briefing.cpp`、`levels/reference.txt` |
| 24 | **技能樹只是畫面，不是另一套解鎖系統**：破關點亮那關教的指令，關卡裡打開時點亮「這關能用的」 | 關卡和解鎖照系列分支計畫不用改；指令之間的依賴本來就是「固定主幹 + 分支」，另外做花星星買技能會跟世界地圖的解鎖打架。之後的指令百科（Docs）用同一個畫面 | `skilltree.cpp`、`levels/skilltree.txt` |
| 25 | 關卡改成 **系列**（`levels/series.txt`），關卡 id = `<系列>/<名稱>`，指令照系列開放 | 照 docs/系列分支計畫.md 的 A、B、C、G | `src/level.cpp`、`levels/series.txt` |
| 26 | **系列配色**：關卡畫面的強調色、地圖底色、電路線跟著關卡所屬系列換（`color:` 原色 / 調暗到 20% / 35%）；主幹、標題、選關維持原本的青色和綠色電路板。格子圖示、機器人、編輯器的語法顏色、紅黃綠狀態色不換 | 一看就知道在哪個系列；圖示和語法顏色不換才不會看不清楚、也不用每個系列重新挑一組 | `ui.h` 的 `SetTheme`、`main.cpp` 的 `ApplyTheme` |
| 27 | **過場是蓋在畫面上的一層**（`App::cut`），不是另一個 `Screen`：先切好底下的畫面（進關卡、回選關…）再打開過場，關掉後直接就是那個畫面 | 系列標題（第一次進某系列的關卡，記 `seen <系列>`）、破關台詞（系列最後一關按結算按鈕、整個系列都破了）、開場（新存檔第一次按 ENTER，記 `seen opening`）都不用記「播完要去哪」；世界地圖要重看也只要呼叫 `OpenSeriesIntro` | `cutscene.cpp` |
| 28 | **世界地圖取代選關畫面**（`levels/map.txt`）：沿銅線**一格一格走**、一整張大地圖、不設星星門檻（計畫的預設）；解鎖看地圖連線：起點和它旁邊一開始開，其他 = 銅線連到破了的關卡（經過開放的分歧點和門） | 新增關卡只要改 `series.txt` 和 `map.txt`；`CoreTest --check` 會模擬進度，確認地圖接線跟系列順序一致（每關在前面都破了時開放、少破一關就不開放） | `mapdata.cpp`（讀檔、解鎖、找路，CoreTest 也用）、`worldmap.cpp`（畫面） |
| 23 | 指令說明放在 **`levels/reference.txt`**，不寫死在 C++ | 改字不用重新編譯；之後的指令百科、Tab 補全（docs/編輯器輔助計畫.md）用同一份。`CoreTest --check` 保證每關 `new:` 都有說明、範例組譯得過、只用那關開放的指令 | `src/reference.cpp`、`coretest.cpp` |

---

## 協作建議

repo：<https://github.com/PeanutGT/Away-So-Much-ASM>。第一次：
```powershell
git clone https://github.com/PeanutGT/Away-So-Much-ASM.git
```
之後每次開工前 `git pull`；做自己的部分時開一個 branch，寫完 push 上去開 PR。
`.gitignore` 已經排除 `bin/`、`obj/`、`dist/`、`.vs/`、`saves/`（每個人自己的進度和程式），不要提交。
PR 開了之後 GitHub Actions 會自動建置並跑全部測試，結果顯示在 PR 下方。

- clone 到自己電腦的一般資料夾就好，**不要放在 OneDrive 同步資料夾裡**：`.vs/`、`obj/` 常常被鎖住或衝突
  （路徑最好也不要有中文，雖然目前測試過可以用）。
- 改 `core.inc` / `shared.h`（契約）之前先在群組講一聲，這兩個檔案改動會影響所有人。
- 所有文字檔都是 UTF-8（`.editorconfig` 已設定），VS 存檔時請不要改成 Big5。
