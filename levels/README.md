# 關卡檔格式

關卡分成幾個**系列**，清單在 [`series.txt`](#系列清單-seriestxt)。每關一個檔案 `levels/<系列>/<名稱>.txt`（UTF-8），
關卡 id 就是 `<系列>/<名稱>`，例如 `dev/adder`；畫面上的編號（`M0`、`D2`…）由程式照清單順序產生。
參考解答放 `solutions/<系列>/<名稱>.asm`，玩家的程式存在 `saves/<系列>/<名稱>.asm`。

```
levels/
  series.txt          系列和關卡順序（程式只看這個檔決定有哪些關卡）
  reference.txt       指令說明（關卡簡報、技能樹、補全清單用）
  skilltree.txt       技能樹的排法
  main/  tutorial.txt boot.txt long-bus.txt follow-wall.txt io-port.txt
  user/  dev/  earth/
```

關卡檔一行一個 `key: value`。`#` 開頭的行是註解，行尾的 ` # 說明` 也會被忽略（`text` / `hint` 除外）。
讀檔程式在 `src/level.cpp` 的 `LoadLevelFile`，格式寫錯時遊戲啟動會在標題畫面顯示哪一行有問題。

```
title: Reverse
text: Read the numbers, then write them in reverse order.
goal: output
dir: right
stars: 16 80
maxclocks: 2000
input: 3 1 4 1 5
output: 5 1 4 1 3
new: PUSH POP
hint: The stack is last-in, first-out.
map:
################
################
##@I..O#########
...（畫幾行、每行幾個字，地圖就多大；這關是 16 × 10）
```

## 欄位

| key | 說明 | 預設 |
|---|---|---|
| `title` | 關卡名稱 | |
| `text` | 上方的目標說明；可以寫好幾行，會接在一起 | |
| `log` | （選用）系統日誌：1–2 行劇情，只顯示在關卡簡報上方（淡色）。`text:` 只留任務說明、不超過 90 字，故事放這裡 | 無 |
| `hint` | 提示，寫好幾行就是好幾條。按 F1 / Hint 打開提示書，一次多翻開一條，由淺到深排：觀念 → 方向 → 接近答案 | |
| `new` | 這關 **新開放** 的指令 / 機器人程序。前面關卡開放過的會自動累積。特殊名稱：`data`（可以用 `.data`）、`PROC`（可以自己寫程序）、`all`（全部開放，測試用）。<br>進關卡時的 **關卡簡報** 會列出這些指令，說明和範例從 `reference.txt` 來（見下面），每個都要有條目 | |
| `ban` | （選用）這關 **故障、不能用** 的指令 / 機器人程序，寫法跟 `new:` 一樣（例如 `ban: TurnLeft`）。只影響這一關，後面的關卡照常繼承。只能禁這關本來就能用的東西，也不能跟同一關的 `new:` 重複。簡報和世界地圖會顯示 Broken，用到時錯誤訊息會說 is broken in this level | 不禁用 |
| `goal` | 過關條件，可以寫多個（全部達成才算）：`exit` 站在 CPU 插槽上、`bits` 撿完所有資料位元、`packets` 所有封包放進插槽、`output` 輸出全部正確、`mem` exit 時記憶體的值對（要寫 `memgoal:`） | `exit` |
| `dir` | 機器人一開始面向：`up` `right` `down` `left` | `right` |
| `stars` | `<積木數> <時脈數>`：積木數 ≤ 第一個數字多一顆星，時脈數 ≤ 第二個數字多一顆星。**用參考解答的數字** | 999 9999 |
| `maxclocks` | 超過就 Timeout | 2000 |
| `maxblocks` | 積木數上限（M2 Long Bus 用來逼玩家用 LOOP） | 不限 |
| `badge` | （選用，最多 8 行）挑戰徽章：`badge: blocks <n> <名稱>`（積木數 <= n）、`badge: clocks <n> <名稱>`（時脈數 <= n）、`badge: without <項目> <名稱>`（不用某個指令 / 程序，寫法跟 `ban:` 一樣）。要比三顆星難（`--check` 檢查），而且要有人拿得到：參考解答拿得到，或另外放 `solutions/<id>.badge.asm`（`--all` 檢查）。簡報和結算視窗會顯示 | 無 |
| `ban` | （選用）這關「故障」不能用的指令或機器人程序，例如 `ban: TurnLeft LOOP`。前面開放過的也會拿掉（只有這一關，後面的關卡照常繼承），技能樹、Tab 補全跟著變暗；程式用到時錯誤訊息寫 broken。關卡簡報和世界地圖會列出來。寫法跟 `new:` 一樣（也可以寫 `data`、`PROC`），但只能禁這關本來就能用的東西，也不能跟同一關的 `new:` 重複，否則讀檔報錯。隱藏系列的 Hardware Failure 用 | 無 |
| `battery` | 電量：每次 Forward 扣 1，用完就 Battery Empty | 沒有電量 |
| `input` | `call ReadInt` 依序讀到的數字（最多 32 個） | |
| `output` | `call WriteInt` 必須依序寫出的數字。**`goal: output` 的關卡至少要有兩組不一樣的答案**（用下面的 `variant:` + `vinput:` / `voutput:`），不然玩家只寫 `mov ax, <答案>` / `call WriteInt` 就能過關；`CoreTest --check` 會擋 | |
| `lock` | `<鎖值> <正確密碼>`：`call ReadLock` 讀到鎖值，`call Unlock` 要給正確密碼。<br>或 `random <運算> <數字> …`：每次執行抽一個鎖值，密碼 = 鎖值依序套用這些運算（xor and or add sub shl shr rol ror），例如 `random xor 0F0Fh shl 2`。CoreTest 會用 8 個鎖值測，寫死密碼的解答過不了 | |
| `flags` | `hidden`：戰爭迷霧，只看得到走過的附近<br>`scandx`：`call Scan` 另外把那一格的參數（高 4 位元：輸送帶方向 0 上 1 右 2 下 3 左、門／開關顏色、傳送門配對）放進 `DX`；病毒、地圖外 = 0。沒寫的關卡 `DX` 不變（舊解答照樣能過） | |
| `map` | 後面接地圖，一直讀到 **空行、下一個 `key:` 行或檔案結尾**。有幾行就是多高、最長那行有幾個字就是多寬，最大 **32 × 20**；比較短的行後面當牆。地圖外面也當牆（撞牆、`call Scan` 回傳 1）。<br>地圖裡的 `#` 開頭的行是牆，不是註解，所以地圖區塊中間不能寫註解 | |
| `code` | （選用）**起始程式**：一行一個 `code:`，冒號後面的內容照原樣（縮排、`;` 註解都保留）。玩家第一次進關卡、還沒有存檔時，程式區先放這段。入門關卡用來給**步驟註解**（例如 `; 1. Look at the tile in front of you`），**不要寫出指令**：試玩回饋寫出指令只留空格跟直接給解答差不多。要留空的指令行可以加 `?`。每行（含縮排）最多 42 個字，再長程式區放不下（`solutions/` 的參考解答也一樣）。`--check` 會檢查：拿掉有 `?` 的行之後組譯得過、只用這關開放的指令，而且**直接跑不能過關** | 空程式 |
| `variant` | （選用）**地圖變體**：寫在 `map:` 後面，接一張完整的地圖（跟 `map:` 一樣的寫法，大小可以不同），可以寫好幾個。進關卡時隨機挑一張，地圖右下角顯示 `Map 2/3`。過關時遊戲會用同一個程式跑其他每一張，有一張過不了就換到那張、不算過關。`CoreTest --all` 每一張都跑。用來逼玩家寫通用的程式（例如用 Scan，不能數格子）。變體不套用 `params:`（大小跟 `map:` 一樣時，門、開關、傳送門的參數沿用 `map:` 的）；可以跟 `deco:` 一起用，但變體的牆要跟 `map:` 一模一樣；`variant:` 後面接一行 `voutput: <數字…>` 可以讓那一張地圖有自己的輸出、`vinput: <數字…>` 有自己的輸入；`stars:` 的時脈數用最長那張的。<br>**只換測資**：`variant:` 底下不畫地圖、直接接 `vinput:` / `voutput:`，就是同一張地圖的另一組輸入和答案，畫面顯示 `Input 2/3`（見下面的「輸出關的測資」） | 無 |
| `vinput` | （選用）接在 `variant:` 後面：那一張地圖 / 那一組測資的輸入（最多 32 個）。沒寫就用 `input:` | `input:` |
| `voutput` | （選用）接在 `variant:` 後面：那一張地圖 / 那一組測資要寫出的答案。沒寫就用 `output:` | `output:` |
| `memgoal` | `goal: mem` 用：`memgoal: <位址> <值…>`，exit 時從這個位址開始的 WORD 要等於這些值（位址要是偶數，不能碰到堆疊）。I/O 紙帶多一列 MEM | 無 |
| `vmem` | （選用）接在 `variant:` 後面：那一組測資的 `memgoal:` 答案（位址一樣）。`goal: mem` 也要有 2 組以上不一樣的答案（`--check`） | `memgoal:` |
| `irq` | `irq: <n>`：每 n 個時脈計時中斷一次：推旗標、推下一塊，跳到玩家的 `Interrupt` PROC，用 `IRET` 回去（中斷處理程序裡不會再中斷）。這種關卡 **只有在中斷裡 ReadInt 才讀得到**（外面是 Input Not Ready） | 沒有中斷 |
| `params` | （選用）要寫在 `map:` 後面，接跟地圖一樣大（或比較小）的 16 進位數字 `0`–`f`，放進該格的高 4 位元：門 / 開關的顏色、傳送門的配對編號。`.` 或空白 = 0 | 全部 0 |

## 地圖字元

| 字元 | 格子 | 代碼（`call Scan` 回傳） |
|---|---|---|
| `.` | 空地 | 0 |
| `#` | 牆 | 1 |
| `*` | 資料位元 | 2 |
| `P` | 封包（`call Pick` 撿起來；拿著時在空的 `S` 上 `call Drop` 放進插槽，在空地 `.` 上 `call Drop` 放回地上變成 `P`） | 3 |
| `S` | 插槽 | 4 |
| `E` | CPU 插槽（終點） | 5 |
| `D` | 門（關） | 6 |
| `d` | 門（開） | 7 |
| `W` | 開關 | 8 |
| `H` | 記憶體映射的門：跟著 WORD `[0380h]`，不是 0 = 開、0 = 關（機器人在門上時不關）。顏色 F 留給它，開關不能用顏色 F | 6 / 7 |
| `L` | 密碼鎖 | 9 |
| `~` | 冰面（無摩擦匯流排） | 10 |
| `O` | 傳送門（jump pointer） | 11 |
| `^` `>` `v` `<` | 輸送帶（往上 / 右 / 下 / 左） | 12 |
| `I` | 輸入台 | 13 |
| `U` | 輸出台 | 14 |
| `@` | 機器人起點（底下是空地） | 0 |
| `X` | 病毒，一開始往右走（底下是空地） | 看到病毒回傳 15 |
| `Y` | 病毒，一開始往下走 | 看到病毒回傳 15 |

地圖外面一律當作牆。

## 裝飾層 deco:（只影響畫面）

`deco:` 接在 `map:`（有 `params:` 就接在它後面）。大小跟 `map:` 一樣，比較短的行、沒寫到的地方當 `.`。可以不寫。組語核心不知道有這一層，所以 **不會影響玩法**。

| 字元 | 意思 |
|---|---|
| `.` | 沒有裝飾，照一般的牆畫 |
| `_` | **留白**：不畫牆，畫背景（主題的 `void.png`，沒有就畫面板底色），讓地圖輪廓不是方形。對機器人來說還是牆 |
| 英文字母、數字 | 裝飾圖的 **左上角**，哪個字元是哪張圖寫在 `assets/deco/deco.txt` |

規則（讀關卡時檢查，錯了在標題畫面和 `CoreTest` 顯示）：

- `_` 和裝飾 **只能放在 `map:` 是 `#` 的格子**。
- 一張裝飾蓋到的格子（例如 2×2 的晶片）都要是 `#`、不能超出地圖、不能跟別的裝飾重疊。
- 字元要在 `deco.txt` 裡有定義。

```
map:
########
#@....E#
########
########
deco:
_......_
........
..C...c.
_......_
```

`assets/deco/deco.txt` 一行一張圖（美術加圖只要改這個檔，不用改程式）：

```
# 字元  檔名（assets/deco/ 底下）  寬 高（格）  說明
C       main/chip.png               2 2          chip
c       main/cap.png                1 1          capacitor
```

**區塊中間不能有空行**：空行代表 `map:` / `params:` / `deco:` 結束。整行都是 `.` 的 `deco:` 列至少要留一個 `.`，不要整行刪掉（後面的列會被當成多餘的行，讀檔時報錯）。

圖還沒畫好也可以先寫進 `deco.txt`：遊戲會畫一個框和字元代替，方便先排版面。

**牆的內部**：上下左右和四個斜角都是牆（或留白、地圖外）的牆，畫 `wall_inner.png`，讓大片的牆不會一格一格看起來很吵。找圖的順序：`assets/themes/<系列>/wall_inner.png` → `assets/tiles/wall_inner.png` → 一般的牆。`void.png` 一樣，最後退回面板底色。

## 指令說明 reference.txt

進關卡時會打開 **關卡簡報**：上面是完整的 `text:`，下面是這關 `new:` 的指令，每個都有用法、一行說明、詳細說明和範例程式。
內容寫在 `levels/reference.txt`（之後的指令百科、Tab 補全也用這份），格式寫在檔案開頭，一個條目長這樣：

```
[loop]
kind: op
syntax: loop label
short: CX = CX - 1, jump if CX != 0
text: Subtracts 1 from CX. If CX is not 0 after that, jumps to label; otherwise goes on to the next line.
example:     mov cx, 3          ; repeat 3 times
example: spin:
example:     call TurnLeft
example:     loop spin          ; CX = 2, 1, 0: stops at 0
see: mov loopz loopnz
```

- 只能用英文（遊戲字型沒有中文）。`short:` 40 字內、`text:` 合計 300 字內、範例最多 9 行、每行 56 字內，超過簡報就放不下。
- **範例不要直接寫出那一關的解法**：用別的情境示範指令怎麼用。
- `CoreTest --check`（`build.ps1` 會自動跑）會檢查：每關 `new:` 都有條目、範例組譯得過、範例 **只用到那一關已經開放的指令**、長度放得進簡報。
- `kind:` 是 `op` / `call` / `syntax` 的指令放在技能樹上；`reg`（暫存器）、`flag`（旗標）、`syntax`（語法）、`tile`（格子）的條目顯示在技能樹上方的 **Registers / Flags / Syntax / Tiles** 分頁，所有關卡都看得到。
- `alias:` 指到另一個條目，不會列在清單裡，只是讓 Ctrl+F2 找得到（`[al]` `alias: AX`、`[jz]` `alias: je`）。

## 技能樹 skilltree.txt

選關畫面和關卡畫面按 F2（或 Skills 按鈕）會打開技能樹：所有指令排成一棵樹，破了某一關，那關 `new:` 的指令就點亮。
`levels/skilltree.txt` 只決定每個指令放在樹的哪裡（說明還是在 `reference.txt`）：

```
trunk: 4FD1FF Forward exit TurnLeft TurnRight mov loop Scan cmp jmp je jne
branch: MEMORY FFB347 .data inc dec Pick Drop
```

- `trunk:` 是最上面一排（最多 11 個），`branch:` 是下面的一直欄（最多 11 欄，太長會捲動）。顏色是 16 進位 RGB，目前用系列色。
- `CoreTest --check` 會檢查：名稱在 `reference.txt` 有條目、沒有重複、每關 `new:` 的指令都在樹上、樹上每個指令都有某一關教。

## 系列清單 series.txt

```
series: dev
title: mov dev, AWAY
after: main
color: B478FF
intro: The devs forgot the hardware long ago. Someone has to clean up underneath.
ending: The devs push a new framework and never notice. The machine runs because of you.
levels: packet-mover adder firewall absolute-signal signed-ranking bit-counter
```

| key | 說明 |
|---|---|
| `series` | 系列 id（英文小寫），也是資料夾名稱。第一個系列是主幹，編號用 `M0`、`M1`…；其他系列用 id 的第一個字母 `U1`、`D1`… |
| `title` | 畫面上的名稱 |
| `after` | 前置系列（可以寫好幾個）。指令會從這些系列繼承；世界地圖做好之前，也代表「這些系列全部破完才開放」 |
| `color` | 系列主色（16 進位 RGB） |
| `intro` / `ending` | 第一次進入 / 全部破完的台詞（過場還沒做，先寫好） |
| `hidden` | `yes` = 還沒開放前不顯示：世界地圖上這個系列還沒開放的節點、只通往它們的銅線都不畫，門打開才看得到 |
| `levels` | 依序列出這個系列的關卡名稱（資料夾裡的檔名，不含 `.txt`）。**新增關卡 = 在這裡加一個名稱** |
| `line` | `line: <名稱> <關卡…>`：從 `levels:` 最後一關分出去的一條支線，可以寫好幾行。每條支線的第一關接在主幹最後一關後面，支線之間互不相連（各自破、各自開放）。要寫在 `levels:` 後面 |

**指令開放規則**：一關能用的指令 = `after:` 系列全部的 `new:` ＋ 同系列前面關卡的 `new:` ＋ 這一關的 `new:`。
系列之間互相看不到：dev 開放的 `DIV`，earth 不能用，除非 earth 自己的關卡也寫在 `new:`。
所以同一個指令可以在不同系列各寫一次 `new:`（例如 `INC` 在 U1、D1、E2 都有）。
有 `line:` 的時候，每條支線從主幹的指令重新累積，看不到另一條支線的 `new:`（dev 的 math 線和 danger 線就是這樣分開的）。

## 自訂關卡 levels/custom/

`levels/custom/` 裡的關卡檔不用寫進 `series.txt` 和 `map.txt`：遊戲自動讀進一個 `custom` 系列（編號 `C1`、`C2`…），
從側邊欄 Custom Levels 進去玩，所有故事關卡開放過的指令都能用。詳見 [custom/README.md](custom/README.md)。

## 世界地圖 map.txt

選關畫面是一張電路板地圖，用文字畫，每個字元一格：

```
start: A
node: A main/tutorial
node: F main/io-port
junction: J
node: d dev/packet-mover
soon: 2 earth
gate: Z user dev earth
map:
..............d
..............|
..A--B--C--D--F
```

| 字元 / key | 意思 |
|---|---|
| `.` 或空白 | 空的電路板，不能走 |
| `-`、`\|`、`+` | 銅線，可以走。程式只看「上下左右有沒有相鄰的銅線或節點」，三種字元只是給人看的 |
| `node: <字元> <關卡 id>` | 關卡節點 |
| `junction: <字元>` | 分歧點：可以走過，不是關卡 |
| `soon: <字元> <系列>` | 預告節點（虛線 `+`），可以走上去但不能進 |
| `gate: <字元> <系列…>` | 門：列的系列全部破完才開 |
| `start: <字元>` | 新存檔 CodeBot 站的位置 |

- **解鎖**：起點和跟起點相連的節點一開始就開放；其他節點 = 銅線連到一個破了的關卡（中間可以經過開放的分歧點和門）。所以「照順序玩」「主幹破完三個系列同時開」都是由**怎麼接線**決定的。
- **讀檔時檢查**（錯了在標題畫面顯示）：每個 `series.txt` 的關卡恰好在地圖上出現一次、字元沒有重複定義、每格銅線都接到節點、每個節點都能從起點走到。
- `CoreTest --check` 另外**模擬進度**：每一關在「前面該破的都破了」時要開放、少破一關就不能開放，接錯線會告訴你是哪一關。

## 改地圖的美術：玩法不能變（基準檔）

`tests/baseline/levels/<系列>/<名稱>.txt` 是每一關 **改寫地圖之前** 的關卡檔。`CoreTest --check`（`build.ps1` 會跑）拿現在的關卡檔跟它比：

- **玩法區** = 基準地圖上所有不是 `#` 的格子。用 `@` 的位置算平移量，玩法區要 **整塊平移、一格都不能改**（`params:` 也一樣）。
- 緊貼玩法區上下左右的格子（包含基準地圖外面那一圈）要是 `#` 或在地圖外。
- 玩法區以外只能是 `#` 或 `.`（不能多放位元、門、病毒…）。多出來的 `.` 被上一條的牆隔開，機器人走不到，但盡量少用。
- 地圖以外的欄位（`title`、`text`、`goal`、`stars`、`new`、`hint`…）跟基準檔一模一樣（註解行不算）。

錯誤訊息會指出第一個不一樣的格子，例如：

```
dev/adder    (6,5) should be '.' (baseline (4,4)), found '*'
dev/adder    (4,4) must stay a wall (next to the play area), found '.'
```

**真的要改某一關的玩法**（另外開 issue 討論過）：在同一個 PR 裡把基準檔也改掉，審查的人看 diff 就知道。新關卡不用基準檔（沒有基準檔的關卡不檢查）。

## 輸出關的測資（不能寫死答案）

`goal: output` 的關卡如果只有一組 `input:` / `output:`，玩家可以不讀輸入、直接寫答案過關（例如 Diff 只要 `mov ax, 2` / `call WriteInt` 5 塊就三星）。
所以每個輸出關除了 `input:` / `output:`，再加兩組測資，寫在檔案最後面：

```
# 另外兩組測資（每組都要過）
variant:
vinput: 4 1 2 3 4 1 2 3 7
voutput: 3
variant:
vinput: 6 9 8 7 6 5 4 0 8 7 6 5 4
voutput: 0
```

- 進關卡時隨機用一組，右下角顯示 `Input 2/3`。過關時遊戲拿同一個程式跑另外兩組，有一組錯就換到那組、不算過關。`CoreTest --all` 每組都跑。
- 每組的答案要不一樣（`CoreTest --check` 會擋）。注意這是「至少一組錯」就不算過，所以只要有一組的答案不同，寫死的程式就過不了。
- 挑測資時順便放進這關要教的陷阱，盡量讓錯的寫法每一組都錯：例如有號比較的關卡每組都放負數；要用 `jc` 讀到沒有輸入的關卡，每組的個數不一樣，而且有一組放 0（拿 `cmp ax, 0` 當結尾的程式才會錯）。
- 測資會影響時脈數：`stars:` 的時脈數用最慢那一組的（`--all` 每組印一行，看 `clocks=`）。
- 答案靠地圖算出來的關卡（例如數地上有幾個封包），用 `variant:` 畫另一張地圖，再接 `vinput:` / `voutput:`（見 `dev/courier-receipt`）。
- 提示裡舉的數字是第一組的，寫成「For example …」，不要讓玩家以為一定是那個數字。

## 做新關卡的流程

1. 在 `levels/<系列>/` 新增 `<名稱>.txt`，再把名稱加進 `series.txt` 那個系列的 `levels:`，然後在 `map.txt` 畫一個節點、接一段銅線、寫 `node:`
2. `new:` 有新指令的話，在 `reference.txt` 加條目，再把名字加進 `skilltree.txt` 的某一排
3. 在 `solutions/<系列>/<名稱>.asm` 寫參考解答
4. `.\bin\Debug\CoreTest.exe dev/adder solutions\dev\adder.asm -v` 一步一步看（關卡也可以寫編號，例如 `D2`）
5. 把解答的積木數 / 時脈數填進 `stars:`。輸出關再加兩組測資（見「輸出關的測資」）
6. `.\bin\Debug\CoreTest.exe --all` 確認每關都過，`.\bin\Debug\CoreTest.exe --check` 確認指令說明齊全、每個關卡檔都在清單裡、每關都有解答。
   `.\bin\Debug\CoreTest.exe --curve` 看學習曲線：一關只教一件新東西、開放的都要用到、解答不要突然長一倍（原則見 [docs/關卡擴充計畫.md](../docs/關卡擴充計畫.md)）
   新關卡也複製一份到 `tests/baseline/levels/<系列>/<名稱>.txt`，之後改畫面的人才不會不小心改到玩法
7. `.\bin\Debug\AwaySoMuch.exe --shot check.png dev/adder:end` 看畫面，`D2:intro` 看關卡簡報，`D2:skills` 看技能樹
