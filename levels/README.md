# 關卡檔格式

每關一個 `levelNN.txt`（UTF-8），`level00.txt` 是教學關（選關畫面顯示 T，可以跳過），正式關卡是 `level01`–`level15`，一行一個 `key: value`。`#` 開頭的行是註解，行尾的 ` # 說明` 也會被忽略（`text` / `hint` 除外）。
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
...（一共 10 行，每行 16 個字元）
```

## 欄位

| key | 說明 | 預設 |
|---|---|---|
| `title` | 關卡名稱 | |
| `text` | 上方的目標說明；可以寫好幾行，會接在一起 | |
| `hint` | 提示，寫好幾行就是好幾條。按 F1 / Hint 打開提示書，一次多翻開一條，由淺到深排：觀念 → 方向 → 接近答案 | |
| `new` | 這關 **新開放** 的指令 / 機器人程序。前面關卡開放過的會自動累積。特殊名稱：`data`（可以用 `.data`）、`PROC`（可以自己寫程序）、`all`（全部開放，測試用）。<br>進關卡時的 **關卡簡報** 會列出這些指令，說明和範例從 `reference.txt` 來（見下面），每個都要有條目 | |
| `goal` | 過關條件，可以寫多個（全部達成才算）：`exit` 站在 CPU 插槽上、`bits` 撿完所有資料位元、`packets` 所有封包放進插槽、`output` 輸出全部正確 | `exit` |
| `dir` | 機器人一開始面向：`up` `right` `down` `left` | `right` |
| `stars` | `<積木數> <時脈數>`：積木數 ≤ 第一個數字多一顆星，時脈數 ≤ 第二個數字多一顆星。**用參考解答的數字** | 999 9999 |
| `maxclocks` | 超過就 Timeout | 2000 |
| `maxblocks` | 積木數上限（第 2 關用來逼玩家用 LOOP） | 不限 |
| `battery` | 電量：每次 Forward 扣 1，用完就 Battery Empty | 沒有電量 |
| `input` | `call ReadInt` 依序讀到的數字（最多 32 個） | |
| `output` | `call WriteInt` 必須依序寫出的數字 | |
| `lock` | `<鎖值> <正確密碼>`：`call ReadLock` 讀到鎖值，`call Unlock` 要給正確密碼。<br>或 `random <運算> <數字> …`：每次執行抽一個鎖值，密碼 = 鎖值依序套用這些運算（xor and or add sub shl shr rol ror），例如 `random xor 0F0Fh shl 2`。CoreTest 會用 8 個鎖值測，寫死密碼的解答過不了 | |
| `flags` | `hidden`：戰爭迷霧，只看得到走過的附近 | |
| `map` | 後面接 **10 行，每行 16 個字元** 的地圖 | |
| `params` | （選用）後面接 10 行 16 個字元的 16 進位數字 `0`–`f`，放進該格的高 4 位元：門 / 開關的顏色、傳送門的配對編號。`.` 或空白 = 0 | 全部 0 |

## 地圖字元

| 字元 | 格子 | 代碼（`call Scan` 回傳） |
|---|---|---|
| `.` | 空地 | 0 |
| `#` | 牆 | 1 |
| `*` | 資料位元 | 2 |
| `P` | 封包 | 3 |
| `S` | 插槽 | 4 |
| `E` | CPU 插槽（終點） | 5 |
| `D` | 門（關） | 6 |
| `d` | 門（開） | 7 |
| `W` | 開關 | 8 |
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

## 做新關卡的流程

1. 改 `levelNN.txt` 的地圖和設定；`new:` 有新指令的話，在 `reference.txt` 加條目，再把名字加進 `skilltree.txt` 的某一排
2. 在 `solutions/levelNN.asm` 寫參考解答
3. `.\bin\Debug\CoreTest.exe NN solutions\levelNN.asm -v` 一步一步看
4. 把解答的積木數 / 時脈數填進 `stars:`
5. `.\bin\Debug\CoreTest.exe --all` 確認每關都過，`.\bin\Debug\CoreTest.exe --check` 確認指令說明齊全
6. `.\bin\Debug\AwaySoMuch.exe --shot check.png NN:end` 看畫面，`NN:intro` 看關卡簡報，`NN:skills` 看技能樹
