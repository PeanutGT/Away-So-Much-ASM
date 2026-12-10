; Level 4 — Bit Collector：沿牆走（第 3 關的寫法）+ 看到資料位元就撿；冰面會一次滑到底
main PROC
again:
    call Scan
    cmp  ax, 1          ; 前面是牆？
    je   turn
    call Forward        ; 空地、冰面、資料位元、終點都走過去（冰面會自己滑）
    cmp  ax, 2          ; Forward 不改 AX：剛剛看到的是資料位元？
    jne  notBit
    call Pick
notBit:
    cmp  ax, 5          ; 剛剛看到的是終點？
    jne  again
    exit
turn:
    call TurnRight
    jmp  again
main ENDP
