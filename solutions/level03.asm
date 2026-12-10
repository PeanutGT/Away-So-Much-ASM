; Level 3 — Follow the Wall：CMP 與條件跳躍（設計文件裡的範例解法）
main PROC
again:
    call Scan
    cmp  ax, 5          ; 前面是終點？
    je   arrive
    cmp  ax, 1          ; 前面是牆？
    jne  go
    call TurnRight
    jmp  again
go:
    call Forward
    jmp  again
arrive:
    call Forward
    exit
main ENDP
