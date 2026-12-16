# 企劃書（Away So Much / ASM）

## 1. 專案目標
以 **x86 MASM 組合語言**（Win32 / Irvine32）實作虛擬 CPU、組譯器、遊戲世界規則與過關判定，並以 **C++17 + raylib** 負責圖形介面、程式編輯器、音效與世界地圖。玩家在遊戲中直接撰寫 16 位元組合語言控制機器人 **CodeBot**，體驗從基礎移動、I/O、記憶體陣列到 Fetch-Decode-Execute 的完整電腦結構。

## 2. 系統架構與現況（Beta · 57 關 · 5 系列）
- **組語核心（`asm/`）**：虛擬 CPU（`cpu.asm`, `exec_alu.asm`, `exec_data.asm`, `exec_flow.asm`）、組譯器（`assemble.asm`）、世界與機器人（`world.asm`, `robot.asm`, `goal.asm`）。
- **C++ 前端（`src/`）**：世界地圖選關（`worldmap.cpp`）、程式編輯器與 Tab 自動補全（`editor.cpp`, `complete.cpp`）、關卡簡報與自動格子說明（`briefing.cpp`）、技能樹（`skilltree.cpp`）、過場劇情（`cutscene.cpp`）、補間移動 / 8-bit 音效 / I/O 紙帶 / 資料流動畫 / BGM（`effects.cpp`, `render.cpp`）。
- **關卡與測試**：
  - `main`（8 關）：BIOS 開機流程與基礎控制
  - `user`（10 關）：記憶體、陣列與字串指令（含 `diff` / `CMPSW`）
  - `dev`（18 關）：運算、封包搬運、病毒閃避與旗標
  - `earth`（16 關）：位元運算、加密鎖、堆疊、傳送門（含 `mirror-signal` / `RCL`, `RCR`）
  - `you`（5 關）：隱藏終章，終點為親手實作 Fetch-Decode-Execute
  - `CoreTest` 自動回歸測試（`--check`, `--all`, `--curve`）與 GitHub Actions CI/CD。

## 3. 誰做什麼
見 [分工.md](分工.md)。

## 4. 交件與授權注意事項（Irvine32 風險處理）
目前專案為了讓組員與 CI/CD 可直接建置，將課本附帶的 `irvine/` 放在 repo 中。公開 repo 交件前建議採以下其中一種方式處理授權風險：
1. **交件前切換為 Private Repo**（或僅提供老師／助教存取權限），並在 `README.md` 註明 `Irvine32` 僅供課程教學與本機建置使用，版權屬 Kip Irvine 所有。
2. **若需維持 Public Repo**：於交件前移除 `irvine/` 目錄（改由 `README.md` 引導使用者自行下載課本範例並設定 `IRVINE` 環境變數或放至 `C:\Irvine`），僅在釋出說明附上課程來源連結。

## 5. 後續進階待辦（Stage 4）
- ✅ 補完 `IMUL`、`IDIV`、`CBW`、`CWD` 與有號平均關卡（Signed Average）
- ✅ 補完 `MOVZX`、`MOVSX` 與 Byte Sensors 關卡；`LEA` 與跳躍表（Dispatcher）；`PUSHA` `POPA` `PUSHF` `POPF`、`RET n`（Call Frame）
- 進階重玩性：分數分布圖、挑戰徽章 `badge:`、`levels/custom/` 自訂關卡
- 評估項目：中文化（Pixel 中文字型 + `LoadFontEx`）、中斷 `irq:` / `iret`、遊戲內關卡編輯器
