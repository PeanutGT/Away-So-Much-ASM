AwaySoMuch 第二個 beta 版：完成 issue #33 大部分的改進建議。遊戲手感和錯誤回饋重做，新增 7 關（共 57 關），終章改成親手寫出 Fetch-Decode-Execute，輸出關也不能再寫死答案。

## 下載與執行
1. 下載 `AwaySoMuch-beta.v.2.zip` 並解壓
2. 執行 `AwaySoMuch.exe`（`levels\` 和 `assets\` 資料夾要跟 exe 放在一起）
3. 存檔會自動建立在旁邊的 `saves\`

需要 Windows 和 [Microsoft Visual C++ 可轉散發套件（x86）](https://aka.ms/vs/17/release/vc_redist.x86.exe)；多數電腦已經裝了。

## 跟 beta.v.1 比

### 手感與回饋（#35、#36）
- 機器人和病毒平滑移動、轉彎，冰面會滑、傳送門會跳；按 F10 單步時還是直接到定位
- 8-bit 音效（啟動時用程式算出來，沒有音檔），每個系列一段配樂；F3 或側邊欄可以關掉
- 出錯：機器人閃紅、地圖震動、出錯那行抖動；過關：電流沿走過的路線跑一圈，星星一顆一顆跳出。按 Enter、Esc、空白鍵或點一下可以跳過
- Wrong Output 會寫出「第幾個輸出寫了什麼、應該是什麼」
- 有輸入輸出的關卡多一條 I/O 紙帶：讀過變灰、寫對打勾、寫錯變紅
- 資料流動畫（`ReadInt`、`WriteInt`、`PUSH`、`POP`），`Jcc` 會畫跳躍箭頭並標出「跳 / 不跳」和看的旗標

### 7 個新關卡（#34、#37）
| 系列 | 關卡 | 內容 |
|---|---|---|
| user | U6 Swap Pairs | 新指令 `XCHG`：兩個兩個交換後寫出去 |
| user | U8 Archive Copy | 新指令 `MOVSW`、`LODSW`：把前 K 筆搬到最後 |
| user | U9 Diff | 新指令 `CMPSW`：找出兩個陣列第一個不同的位置 |
| dev | D6 Area Scan | 新指令 `MUL`：面積超過 16 位元，要寫 `AX` 和 `DX` |
| earth | E2 Inverted Uplink | 新指令 `NOT`：密碼是鎖值每個位元反過來 |
| earth | E15 Mirror Signal | 新指令 `RCL`、`RCR`：把 16 位元整個左右翻轉 |
| you | Y5 Fetch Decode Execute | 新的最後一關：把輸入當成指令，自己取指令、解碼、執行 |

### 劇情與教學（#36、#37）
- 每關簡報上方多一行系統日誌（`log:`），各系列第 3、6 關後有中段過場
- 第一次玩 Tutorial 有 5 步導覽；第一次遇到冰面、輸送帶、門等新格子，簡報會自動說明
- 同一關失敗 5 次或連續 3 次同樣的錯，Hint 按鈕會閃
- 有時脈上限的關卡多一條倒數條
- 組譯錯誤改成白話說明，例如 `mov ax, bl` 會說運算元大小不合
- 試玩紀錄寫到 `saves/playtest.csv`

### 關卡調整（#34、#36、#37、#38）
- 難度曲線：`ice-brake` 移到 `bit-collector` 前面當冰面入門、`airlock` 移到 `firewall` 前面當門和開關入門、`needle` 和 `fast-gate` 前移、`SUB` 提前到 `adder` 開放、`log-counter` 改成只數 `200`
- 輸出關都有 3 組測資，進關卡時隨機用一組，過關時會拿同一個程式跑另外兩組，寫死答案過不了
- `mov you, ASM` 的 3 張地圖位元數不同，不能直接寫答案
- 6 關補到 5 條提示，太長的任務說明縮短

### 開發
- GitHub Actions：每個 PR 自動建置、跑全部測試；推 `AwaySoMuch-*` tag 自動打包發布（這一版就是這樣發布的）
- `CoreTest --check` 會擋只有一組答案的輸出關

## 從 beta.v.1 升級
- 把舊的 `saves\` 複製到新資料夾，星星和程式都保留（存檔用關卡名稱，不是代號）
- **關卡代號變了**：新關卡插在中間，例如 `sorting-core` 從 U6 變成 U10、`needle` 從 D17 變成 D13
- 輸出關多了測資，以前過關的程式如果只對第一組有效，重玩時會在另一組出錯；已經拿到的星星不會被收回

## 已知問題
- 遊戲畫面只有英文
- 玩家看過三組答案後，還是可以寫「認測資」的程式過關
- earth 系列的 `wormhole-relay` 簡化版、`low-power` 入門關，和 dev 最後的綜合關卡還沒做（見 issue #33）
- 新關卡和新功能還沒有很多人實際試玩過，難度和音量可能之後再調
