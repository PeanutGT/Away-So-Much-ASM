; CoreTest tests\cpu_test2.txt tests\cpu_test2.asm
; XCHG 和字串指令（MOVS / CMPS / SCAS / STOS / LODS、REP）。
; 跟 cpu_test 分開放，因為一關的 output 最多 32 個
.data
arr   WORD 10, 20, 30, 40
bytes BYTE 1, 2, 3
buf   WORD 0, 0, 0, 0
bbuf  BYTE 0, 0, 0

.code
main PROC
    call Forward                ; 站上輸出台
    ; 1. XCHG 兩個暫存器
    mov  ax, 5
    mov  bx, 9
    xchg ax, bx
    call WriteInt               ; 9
    mov  ax, bx
    call WriteInt               ; 5
    ; 2. XCHG 暫存器和記憶體
    mov  ax, 77
    xchg ax, arr
    call WriteInt               ; 10
    mov  ax, arr
    call WriteInt               ; 77
    ; 3. REP STOSW：CX 次，DI 往前走
    cld
    mov  ax, 3
    mov  di, OFFSET buf
    mov  cx, 4
    rep  stosw
    mov  ax, buf+6
    call WriteInt               ; 3
    mov  ax, di
    sub  ax, OFFSET buf
    call WriteInt               ; 8
    mov  ax, cx
    call WriteInt               ; 0
    ; 4. REP MOVSB
    mov  si, OFFSET bytes
    mov  di, OFFSET bbuf
    mov  cx, 3
    rep  movsb
    mov  al, bbuf+2
    mov  ah, 0
    call WriteInt               ; 3
    ; 5. LODSB 只改 AL
    mov  si, OFFSET bytes
    mov  ax, -256
    lodsb
    call WriteInt               ; -255
    ; 6. REPNE SCASW 找到就停
    mov  ax, 30
    mov  di, OFFSET arr
    mov  cx, 4
    repne scasw
    mov  ax, cx
    call WriteInt               ; 1
    ; 7. REPE CMPSB 不一樣就停
    mov  bbuf+1, 9
    mov  si, OFFSET bytes
    mov  di, OFFSET bbuf
    mov  cx, 3
    repe cmpsb
    mov  ax, cx
    call WriteInt               ; 1
    mov  ax, si
    sub  ax, OFFSET bytes
    call WriteInt               ; 2
    ; 8. STD 讓 SI 往回走
    std
    mov  si, OFFSET arr
    add  si, 6
    lodsw
    lodsw
    cld
    call WriteInt               ; 30
    ; 9. CX = 0 時 REP 什麼都不做
    mov  cx, 0
    mov  di, OFFSET buf
    rep  stosw
    mov  ax, di
    sub  ax, OFFSET buf
    call WriteInt               ; 0
    exit
main ENDP
