AwaySoMuch 第三個 beta 版：issue #33 全部完成。CPU 補完剩下的指令，新增 11 關（共 68 關），加上挑戰徽章、幽靈回放、班級排行榜、每日挑戰、自訂關卡和遊戲內關卡編輯器，還有記憶體目標、記憶體映射的門和計時中斷。

## 下載與執行
1. 下載 `AwaySoMuch-beta.v.3.zip` 並解壓
2. 執行 `AwaySoMuch.exe`（`levels\` 和 `assets\` 資料夾要跟 exe 放在一起）
3. 存檔會自動建立在旁邊的 `saves\`

需要 Windows 和 [Microsoft Visual C++ 可轉散發套件（x86）](https://aka.ms/vs/17/release/vc_redist.x86.exe)；多數電腦已經裝了。

## 跟 beta.v.2 比

### CPU 指令補完（#39、#41）
- 新指令：`IMUL` `IDIV` `CBW` `CWD` `MOVZX` `MOVSX` `LEA` `PUSHA` `POPA` `PUSHF` `POPF` `IRET`
- `RET n`、用暫存器或記憶體當目標的 `jmp` / `call`（跳躍表）、`.data` 裡的 WORD 可以放標籤
- **計時中斷**：關卡寫 `irq: <n>`，每 n 個時脈 CPU 推旗標和返回位址，跳到玩家的 `Interrupt` PROC，用 `IRET` 回去
- **記憶體目標**：`goal: mem` 要求 exit 時記憶體裡存著指定的值，I/O 紙帶多一列 MEM
- **記憶體映射的門**：地圖上的 `H` 跟著記憶體 `[0380h]` 開關

### 11 個新關卡（#39、#41）
| 系列 | 關卡 | 內容 |
|---|---|---|
| user | U11 Memory Dump | `goal: mem`：把輸入存進記憶體 0300h 開始的位置 |
| user | U12 Mapped Door | 寫記憶體 `[0380h]` 打開閘門 |
| dev | D14 Signed Average | `IDIV`、`CWD`：有號的加權平均 |
| dev | D15 Byte Sensors | `MOVZX`、`MOVSX`：拆開感測器送來的位元組 |
| dev | D16 Dispatcher | 跳躍表：最多 30 塊積木，用 `jmp` 記憶體 |
| dev | D22 GC Sweep | 綜合關：送封包、數剩下的、閃病毒 |
| earth | E5 Portal Hop | 傳送門入門 |
| earth | E8 Call Frame | `PUSHA`、`POPA`、`RET n`：自己寫有參數的 PROC |
| earth | E9 Low Power | 電池入門：電量剛好夠走完 |
| earth | E20 Last Ping | earth 最後一關：XOR 解密倒過來的訊息再開閘門 |
| you | Y3 Timer Interrupt | `IRET`：輸入只在計時中斷時才到 |

dev 系列分成數學線和危險線兩條路。

### 重玩（#40）
- **挑戰徽章**：部分關卡有額外的挑戰（例如不用 `.data`、指定積木數或時脈），過關畫面和簡報會顯示
- **幽靈回放**：重玩時顯示你最快那次的路線，F7 開關
- **成績碼與班級排行榜**：過關後按 Copy Code（C）複製成績碼，全班的碼收集到 `saves/class.txt`，結算畫面會畫出排名；成績碼有檢查碼，改過的會被忽略
- **每日挑戰**：每天挑一關已經過的關卡，三星就算完成，會記連續天數
- **自訂關卡**：把關卡檔放進 `levels\custom\` 就能玩（側邊欄 → Custom Levels），所有指令都開放，附一關範例 Max Finder

### 遊戲內關卡編輯器（#42）
- Custom Levels → **New Level** 或某一關的 **Edit**
- 用筆刷畫地圖，填標題、說明、過關條件、輸入輸出、星星門檻，可以改地圖大小
- **Save**（Ctrl+S）存成 `levels\custom\<標題>.txt`，**Test**（F5）直接試玩
- 編輯器沒有的欄位（提示、徽章、多組測資）會保留，要加的話用文字編輯器改關卡檔

### 其他
- 側邊欄多了 Language，可以切換成中文介面（只翻了選單、按鈕、錯誤訊息和關卡說明；預設英文）
- `CoreTest --check` 新增：徽章要比三星難、任務說明不能超過 90 字、記憶體目標的關卡也要有 2 組以上答案

## 從 beta.v.2 升級
- 把舊的 `saves\` 複製到新資料夾，星星和程式都保留（存檔用關卡名稱，不是代號）
- **關卡代號變了**：新關卡插在中間，earth 系列也重新排序（例如 `dark-core` 從 E7 變成 E10、`mirror-signal` 從 E15 變成 E19）
- `new: Battery` 從 `dark-core` 移到新的 `low-power`

## 已知問題
- 關卡編輯器的畫圖和打字、語言切換只用截圖測過，還沒有人實際操作很久
- 編輯器不能編輯多組測資（`variant:`）、提示和徽章
- 中文介面還沒翻提示和指令說明；中文字型用 Windows 內建的 Noto Sans TC，沒有的電腦只能用英文
- 難度曲線還有 4 關被 `--curve` 標出來（boot、adder、airlock、reverse），之後再調
- 新關卡和新功能還沒有很多人實際試玩過
