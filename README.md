# Away So Much (ASM)

**用真正的 x86 組合語言，帶一個小機器人走過電腦內部的世界。**

![標題畫面](docs/images/title.png)

## 遊戲簡介

主角 **CodeBot** 是住在電腦裡的小機器人。你寫 x86 MASM 程式（16 位元暫存器）控制它：
`call Forward` 往前走、`call Scan` 看前面是什麼、用 `cmp` 和 `jne` 判斷、用 `loop` 重複，
帶它避開牆和病毒，搬運資料，最後走到 CPU 插槽。

遊戲名稱 Away So Much 縮寫是 ASM，跟組合語言同名。每一章都有某個東西「離開太久、離得太遠」，
最後只剩 CodeBot 和最底層的 ASM 撐住整台機器。

執行你程式的虛擬 CPU、組譯器和遊戲規則也全部是用 MASM 寫的。

## 故事與章節

| 章節 | 故事 | 學到什麼 |
|---|---|---|
| **BOOT SEQUENCE**（8 關） | 電腦剛開機，CodeBot 醒來 | 移動、`loop`、`call Scan`、條件跳躍 |
| **mov user, AWAY**（12 關） | 使用者只是去泡杯茶，但對 CPU 來說已經過了好幾百年，快取變成遺跡 | 陣列、`.data`、搜尋、排序 |
| **mov dev, AWAY**（22 關） | 工程師離硬體太遠，留下漏掉的封包、壞掉的運算和沒更新的病毒 | 輸入輸出、算術、有號數、位元運算 |
| **mov earth, AWAY**（20 關） | CodeBot 在飛出太陽系的探測器裡，離地球幾十億公里，只能靠自己 | 加密、堆疊、副程式、電量限制 |
| **mov you, ASM**（隱藏，6 關） | 三章都破完才會開放 | 終章 |

開機序列破完以後，三章可以照任意順序玩。

![世界地圖](docs/images/world-map.png)

## 遊戲畫面

左邊是地圖，右邊寫程式，下面即時顯示暫存器、旗標和記憶體。可以一步一步執行、倒退、設中斷點。

![user 章：冰面上收集資料](docs/images/level-user.png)

![earth 章：黑暗中讀星圖](docs/images/level-earth.png)

過關看積木數和時脈數拿星星，結算畫面可以複製成績碼。

![過關畫面](docs/images/level-clear.png)

**技能樹**列出全部指令，每一個都有說明和範例。

![技能樹](docs/images/skill-tree.png)

**關卡編輯器**可以自己畫地圖、出題目，存成自訂關卡（說明見 [levels/custom/README.md](levels/custom/README.md)）。

![關卡編輯器](docs/images/level-editor.png)

其他功能：
- 每日挑戰
- 幽靈重播（最快那次過關的路線）
- 每章各自的配樂和 8-bit 音效
- 自動補全
- 繁體中文介面（側邊欄 Language 切換）

## 執行環境

- **Windows 10 / 11**（64 位元或 32 位元都可以）
- **Microsoft Visual C++ 可轉散發套件（x86）**：大部分電腦已經裝了。打不開、說找不到 `VCRUNTIME140.dll` 的話，到 Microsoft 官網下載 x86 版安裝。
- 螢幕 1280 × 800 以上（視窗可以拉大、Alt+Enter 全螢幕）

## 下載與遊玩

1. 到 [Releases](https://github.com/PeanutGT/Away-So-Much-ASM/releases) 下載最新的 `AwaySoMuch-*.zip`
2. 解壓縮，執行 `AwaySoMuch.exe`
3. 存檔在同一個資料夾的 `saves\`，要重玩就刪掉它

## 基本操作

| 按鍵 | 功能 |
|---|---|
| 方向鍵 / 點節點 | 世界地圖上移動，Enter 進關 |
| 直接打字 | 寫程式（Tab 補全、Ctrl+Z 復原、Ctrl+S 存檔） |
| F5 | 執行 / 暫停 |
| F10 / F9 | 執行一步 / 倒退一步 |
| F4 | 重來 |
| F1 | 看提示 |
| F2 | 技能樹（Ctrl+F2：看游標所在指令的說明） |
| F3 | 音效開關 |
| 點程式區最左邊 | 設中斷點 |
| 地圖上滾輪 / 拖曳 | 縮放 / 移動地圖 |
| Alt+Enter | 全螢幕 |
| Esc | 回上一頁 |

## 自己建置

需要 Visual Studio 2022 或 2026，安裝「使用 C++ 的桌面開發」。clone 下來後執行：

```powershell
.\build.ps1 -Release
```

執行檔在 `bin\Release\AwaySoMuch.exe`。
程式架構、測試和分工見 [docs/開發說明.md](docs/開發說明.md)。

---

組合語言課程小組期末專案。組語部分使用 Kip Irvine 的 Irvine32 函式庫（課本範例），圖形介面使用 [raylib](https://www.raylib.com/)。
