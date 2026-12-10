; Level 10 — Dark Core：右手摸牆。每一步先試右邊，再試前面、左邊，死路才回頭
; 只有真的往前走才耗電，所以先 Scan 再決定方向
main PROC
again:
    call Face               ; 轉向要走的方向
    call Forward
    cmp  ax, 5              ; Face 最後一次 Scan 看到的是終點？
    jne  again
    exit
main ENDP

; Face：轉向右手法則的下一個方向。回傳 AX = 那個方向的格子（不是牆）
Face PROC
    call TurnRight          ; 1. 右邊
    call Scan
    cmp  ax, 1
    jne  ok
    call TurnLeft           ; 2. 前面
    call Scan
    cmp  ax, 1
    jne  ok
    call TurnLeft           ; 3. 左邊
    call Scan
    cmp  ax, 1
    jne  ok
    call TurnLeft           ; 4. 死路：回頭
    call Scan
ok:
    ret
Face ENDP
