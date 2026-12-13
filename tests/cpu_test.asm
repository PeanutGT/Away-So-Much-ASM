; CoreTest tests\cpu_test.txt tests\cpu_test.asm
; 每一段測一個 CPU 語意，結果用 WriteInt 跟 cpu_test.txt 的 output 比對
.data
arr   WORD 10, 20, 30, 40
bytes BYTE 1, 2, 3
total WORD 0
minus BYTE -1                   ; 負的初始值存成 0FFh
buf   WORD 0, 0, 0, 0
bbuf  BYTE 0, 0, 0
N = 7

.code
main PROC
    call Forward                ; 站上輸出台
    ; 1. OFFSET + [si] + 位移
    mov  si, OFFSET arr
    mov  ax, [si]
    add  ax, [si+2]
    call WriteInt               ; 30
    ; 2. arr[si] 定址
    mov  si, 4
    mov  ax, arr[si]
    add  ax, arr[si+2]
    call WriteInt               ; 70
    ; 3. BYTE 變數 + 8 位元暫存器
    mov  al, bytes+2
    mov  ah, 0
    call WriteInt               ; 3
    ; 4. ADD 產生進位；INC 不改 CF
    mov  ax, 0FFFFh
    add  ax, 1
    inc  bx
    mov  ax, 1
    jc   carryOk
    mov  ax, 99
carryOk:
    call WriteInt               ; 1
    ; 5. 有號比較：-1 < 1
    mov  ax, -1
    cmp  ax, 1
    mov  ax, 2
    jl   signedOk
    mov  ax, 98
signedOk:
    call WriteInt               ; 2
    ; 6. 無號比較：0FFFFh > 1
    mov  ax, -1
    cmp  ax, 1
    mov  ax, 3
    ja   unsignedOk
    mov  ax, 97
unsignedOk:
    call WriteInt               ; 3
    ; 7. XOR + SHL（第 8 關的公式）
    mov  ax, 1234h
    xor  ax, 0F0Fh
    shl  ax, 2
    call WriteInt               ; 74ECh = 29932
    ; 8. PUSH / POP + 自己寫的 PROC
    mov  ax, 5
    push ax
    mov  ax, 6
    call Double
    pop  bx
    add  ax, bx
    call WriteInt               ; 17
    ; 9. 寫記憶體
    mov  total, 100
    add  total, 23
    mov  ax, total
    call WriteInt               ; 123
    ; 10. LENGTHOF / SIZEOF / TYPE
    mov  ax, LENGTHOF arr
    add  ax, SIZEOF arr
    add  ax, TYPE arr
    call WriteInt               ; 4 + 8 + 2 = 14
    ; 11. AH / AL 是 AX 的兩半
    mov  ax, 0
    mov  ah, 1
    mov  al, 2
    call WriteInt               ; 0102h = 258
    ; 12. NEG + SAR
    mov  ax, 8
    neg  ax
    sar  ax, 1
    call WriteInt               ; -4
    ; 13. RCL 讀進 CF
    mov  ax, 0
    mov  bx, 0FFFFh
    add  bx, 1                  ; CF = 1
    rcl  ax, 1
    call WriteInt               ; 1
    ; 14. 常數
    mov  ax, N
    call WriteInt               ; 7
    ; 15. CMP 不改運算元、NOT
    mov  ax, 0
    not  ax
    call WriteInt               ; -1
    ; 16. 標籤和含 [ ] 的指令寫在同一行
    mov  si, 0
    mov  ax, 0
    mov  cx, 3
sum3: add  al, bytes[si]
    inc  si
    loop sum3
    call WriteInt               ; 6
    ; 17. BYTE -1 的初始值
    mov  al, minus
    mov  ah, 0
    call WriteInt               ; 255
    ; 18. DIV 16 位元：AX = DX:AX / x，DX = 餘數
    mov  dx, 0
    mov  ax, 100
    mov  bx, 7
    div  bx
    call WriteInt               ; 商 14
    mov  ax, dx
    call WriteInt               ; 餘數 2
    ; 19. DIV 8 位元：AL = AX / x，AH = 餘數
    mov  ax, 100
    mov  bl, 7
    div  bl
    call WriteInt               ; AH = 2、AL = 14 → 020Eh = 526
    ; 20. DIV 會用到 DX：DX:AX = 0001:0000h = 65536
    mov  dx, 1
    mov  ax, 0
    mov  cx, 4
    div  cx
    call WriteInt               ; 16384
    ; 21. MUL 16 位元：DX:AX = AX * x，放不進 AX 時 CF = 1
    mov  ax, 300
    mov  bx, 300
    mul  bx                     ; 90000 = 0001:5F90h
    mov  si, dx
    mov  di, 0
    adc  di, 0                  ; DI = CF
    call WriteInt               ; AX = 5F90h = 24464
    mov  ax, si
    call WriteInt               ; DX = 1
    mov  ax, di
    call WriteInt               ; CF = 1
    ; 22. MUL 8 位元：AX = AL * x
    mov  ax, 0
    mov  al, 20
    mov  bl, 13
    mul  bl
    call WriteInt               ; 260
    ; 23. XCHG 兩個暫存器
    mov  ax, 5
    mov  bx, 9
    xchg ax, bx
    call WriteInt               ; 9
    mov  ax, bx
    call WriteInt               ; 5
    ; 24. XCHG 暫存器和記憶體
    mov  ax, 77
    xchg ax, arr
    call WriteInt               ; 10
    mov  ax, arr
    call WriteInt               ; 77
    ; 25. REP STOSW：CX 次，DI 往前走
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
    ; 26. REP MOVSB
    mov  si, OFFSET bytes
    mov  di, OFFSET bbuf
    mov  cx, 3
    rep  movsb
    mov  al, bbuf+2
    mov  ah, 0
    call WriteInt               ; 3
    ; 27. LODSB 只改 AL
    mov  si, OFFSET bytes
    mov  ax, -256
    lodsb
    call WriteInt               ; -255
    ; 28. REPNE SCASW 找到就停
    mov  ax, 30
    mov  di, OFFSET arr
    mov  cx, 4
    repne scasw
    mov  ax, cx
    call WriteInt               ; 1
    ; 29. REPE CMPSB 不一樣就停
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
    ; 30. STD 讓 SI 往回走
    std
    mov  si, OFFSET arr
    add  si, 6
    lodsw
    lodsw
    cld
    call WriteInt               ; 30
    ; 31. CX = 0 時 REP 什麼都不做
    mov  cx, 0
    mov  di, OFFSET buf
    rep  stosw
    mov  ax, di
    sub  ax, OFFSET buf
    call WriteInt               ; 0
    exit
main ENDP

Double PROC
    add  ax, ax
    ret
Double ENDP
