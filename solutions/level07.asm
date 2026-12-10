; Level 7 — Firewall：踩開關開門，在病毒走廊旁邊等：先等病毒經過（LOOPNZ），再等它離開（LOOPZ），馬上衝
main PROC
    mov  cx, 7
walk:
    call Forward            ; 途中踩到開關 (W)，門 (D) 打開
    loop walk               ; 停在病毒走廊旁邊 (9,5)
    mov  cx, 100
seek:
    call Scan
    cmp  ax, 15             ; 前面是病毒？
    loopnz seek             ; 還沒看到就繼續等
    mov  cx, 100
pass:
    call Scan
    cmp  ax, 15
    loopz pass              ; 病毒還在前面就繼續等
    call Forward            ; 病毒剛離開：馬上穿過走廊，中間不能多花時脈
    call Forward
    call Forward
    call Forward
    exit
main ENDP
