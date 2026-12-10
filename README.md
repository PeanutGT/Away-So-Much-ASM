# Away So Much (ASM)

組合語言（x86 MASM）小組期末專案。

## 環境需求

- Windows + Visual Studio（安裝「使用 C++ 的桌面開發」，內含 MASM `ml.exe`）
- [Irvine32 函式庫](https://asmirvine.com/)：解壓到例如 `C:\Irvine`

## 建置與執行

### 方法一：命令列（推薦，大家設定一致）

1. 開啟「**x86 Native Tools Command Prompt for VS**」（一定要 x86，Irvine32 是 32 位元）
2. 設定 Irvine32 路徑（只要做一次）：
   ```bat
   setx IRVINE C:\Irvine
   ```
   設完重開命令提示字元。
3. 在專案根目錄執行：
   ```bat
   build.bat        &REM 建置 build\main.exe
   build.bat run    &REM 建置後直接執行
   ```

### 方法二：Visual Studio 專案

建立空的 C++ 專案 → 專案右鍵「建置相依性 → 自訂」勾選 **masm** → 加入 `src\*.asm` →
專案屬性設定 `Microsoft Macro Assembler → Include Paths` 與 `Linker → Additional Library Directories` 為 `C:\Irvine`，
`Linker → Input` 加 `Irvine32.lib`，平台選 **x86**。VS 產生的檔案已被 `.gitignore` 排除，不要提交。

## 目錄結構

```
src/        組合語言原始碼（main.asm 為進入點）
docs/       企劃、分工、報告資料
build/      建置輸出（不進 git）
build.bat   建置腳本
```

## 小組協作

寫之前先 `git pull`，寫完 commit 再 push。分工寫在 [`docs/plan.md`](docs/plan.md)。
