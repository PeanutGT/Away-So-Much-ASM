AwaySoMuch 第一個 beta 版：關卡從 32 關增加到 50 關，隱藏終章《mov you, ASM》開放，CPU 補上 XCHG 和字串指令。

## 下載與執行
1. 下載 `AwaySoMuch-beta.v.1.zip` 並解壓
2. 執行 `AwaySoMuch.exe`（`levels\` 和 `assets\` 資料夾要跟 exe 放在一起）
3. 存檔會自動建立在旁邊的 `saves\`

需要 Windows 和 [Microsoft Visual C++ 可轉散發套件（x86）](https://aka.ms/vs/17/release/vc_redist.x86.exe)；多數電腦已經裝了。

## 跟 alpha.v.10 比

### 14 個新關卡（#28、#31）
| 系列 | 關卡 | 內容 |
|---|---|---|
| user | U7 Ice Brake | 冰面上用關著的門煞車，踩開關後一路滑過去 |
| dev | D11 Airlock | 雙門氣閘：開關會同時反轉同色的門 |
| dev | D12 Virus Trap | 等病毒走進隔間，再把門關上 |
| dev | D13 Legacy Patch | 起始程式是一段有 2 個 bug 的舊程式，修好它 |
| dev | D14 Overflow Alarm | 新指令 `JO` / `JNO`：有號溢位（OF）和進位（CF）的差別 |
| dev | D15 Odometer | 新指令 `SUB` / `SBB`：32 位元減法 |
| dev | D16 Courier Receipt | 送完封包，再算剩幾個 |
| dev | D17 Needle | 新指令 `REP` / `STOSW` / `SCASW`：用字串指令找資料 |
| earth | E9 Wormhole Relay | 傳送門不改面向，3 張地圖輪流出現 |
| earth | E10 Momentum Surf | 只有 3 格電量，靠輸送帶和冰面移動 |
| earth | E11 Parity Check | 新指令 `OR`、`JP` / `JNP`：同位元檢查 |
| earth | E12 Packet Packer | 新指令 `ROL` / `ROR`：把 4 位元的資料打包 |
| earth | E13 Signpost | `call Scan` 會把輸送帶方向放進 DX，看路標走 |
| earth | E14 Fast Gate | 時脈高爾夫：11 個時脈內算出密碼 |

### 隱藏終章《mov you, ASM》（#30，加上 #29 的部分內容）
main、user、dev、earth 全部破完，dev 最後的 ASM 門會打開，出現 4 關。門打開之前地圖上看不到它們。
- **Y1 Hardware Failure**：TurnLeft 和 LOOP 系列都壞了，用 3 次 TurnRight 和 `dec` + `jne` 自己湊
- **Y2 Stack Frame Maze**：全黑迷宮，3 張地圖的位元數都不同，要寫會呼叫自己的 PROC（遞迴）
- **Y3 Clockwork Heartbeat**：抓準病毒經過的節拍再穿過去
- **Y4 mov you, ASM**：32×20 的總決戰，三個系列的機制全部用上

### 引擎
- 關卡檔新欄位 `ban:`：讓指令在這一關「故障」不能用，簡報和世界地圖會用紅字列出來
- CPU 新增 `XCHG` 和字串指令 `MOVS`、`CMPS`、`SCAS`、`STOS`、`LODS`（可以加 `REP` / `REPE` / `REPNE`），每重複一次花 1 個時脈、算 1 個積木
- `call Drop` 可以把封包放在空地上（以前會出錯）
- 關卡加上 `flags: scandx` 時，`call Scan` 會把格子的設定（輸送帶方向、門的顏色等）放進 DX
- 技能樹新增 STRINGS 分支

## 從 alpha 版升級
- 把舊的 `saves\` 複製到新資料夾，星星和程式都保留
- 舊關卡的地圖和數字都沒變，已經破過的關卡不用重玩

## 已知問題
- 遊戲畫面只有英文
- 新關卡大多還沒有地圖外形和裝飾圖
- 隱藏終章 4 關還沒有人實際試玩過，難度可能之後再調
