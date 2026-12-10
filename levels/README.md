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
| `new` | 這關 **新開放** 的指令 / 機器人程序。前面關卡開放過的會自動累積。特殊名稱：`data`（可以用 `.data`）、`PROC`（可以自己寫程序）、`all`（全部開放，測試用） | |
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

## 做新關卡的流程

1. 改 `levelNN.txt` 的地圖和設定
2. 在 `solutions/levelNN.asm` 寫參考解答
3. `.\bin\Debug\CoreTest.exe NN solutions\levelNN.asm -v` 一步一步看
4. 把解答的積木數 / 時脈數填進 `stars:`
5. `.\bin\Debug\CoreTest.exe --all` 確認每關都過
6. `.\bin\Debug\AwaySoMuch.exe --shot check.png NN:end` 看畫面
