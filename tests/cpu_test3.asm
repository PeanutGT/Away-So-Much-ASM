; CoreTest tests\cpu_test3.txt tests\cpu_test3.asm
; 階段 4 的指令：IMUL / IDIV / CBW / CWD、MOVZX / MOVSX / LEA、
; PUSHA / POPA / PUSHF / POPF、RET n 和 [bp+n] 參數、跳躍表（間接 JMP / CALL）
.data
sb    SBYTE -5
ub    BYTE 250
arr   WORD 11, 22, 33
table WORD caseA, caseB, caseC
procs WORD addTen
target WORD afterJ2

.code
main PROC
    call Forward                ; 站上輸出台
    ; 1. IMUL 16 位元：-300 * 200 = -60000 → DX:AX，CF = OF = 1
    mov  ax, -300
    mov  bx, 200
    imul bx
    mov  cx, ax                 ; 低半部 15536
    mov  ax, dx
    call WriteInt               ; -1
    mov  ax, cx
    call WriteInt               ; 5536
    mov  ax, 0
    adc  ax, 0
    call WriteInt               ; 1（CF）
    ; 2. IMUL 8 位元：AL = -7, BL = 6 → AX = -42，CF = 0
    mov  al, -7
    mov  bl, 6
    imul bl
    call WriteInt               ; -42
    ; 3. CWD + IDIV：-1000 / 7 = -142 餘 -6
    mov  ax, -1000
    cwd
    mov  bx, 7
    idiv bx
    call WriteInt               ; -142
    mov  ax, dx
    call WriteInt               ; -6
    ; 4. CBW + IDIV 8 位元：-100 / -9 = 11 餘 -1
    mov  al, -100
    cbw
    mov  bl, -9
    idiv bl
    mov  cl, ah                 ; 餘數
    cbw                         ; AX = AL 有號延伸
    call WriteInt               ; 11
    mov  al, cl
    cbw
    call WriteInt               ; -1
    ; 5. MOVSX / MOVZX
    movsx ax, sb
    call WriteInt               ; -5
    movzx ax, ub
    call WriteInt               ; 250
    mov  bl, 200
    movsx ax, bl
    call WriteInt               ; -56
    ; 6. LEA
    mov  si, 2
    lea  bx, arr[si]
    mov  ax, [bx]
    call WriteInt               ; 22
    ; 7. PUSHA / POPA：中間改掉的暫存器都回來，SP 也回到原位
    mov  ax, 1
    mov  cx, 2
    mov  dx, 3
    mov  di, sp
    pusha
    mov  ax, 0
    mov  cx, 0
    mov  dx, 0
    popa
    add  ax, cx
    add  ax, dx
    call WriteInt               ; 6
    mov  ax, sp
    sub  ax, di
    call WriteInt               ; 0
    ; 8. PUSHF / POPF：還原 CF
    mov  ax, 0FFFFh
    add  ax, 1                  ; CF = 1
    pushf
    add  ax, 1                  ; CF = 0
    popf
    mov  ax, 0
    adc  ax, 0
    call WriteInt               ; 1
    ; 9. [bp+n] 參數 + RET n：sum(40, 2)
    push 40
    push 2
    mov  di, sp
    call sum
    call WriteInt               ; 42
    mov  ax, sp
    sub  ax, di
    call WriteInt               ; 4（兩個參數已經清掉）
    ; 10. 跳躍表：JMP table[bx]
    mov  bx, 4                  ; 第 3 項 → caseC
    jmp  table[bx]
caseA:
    mov  ax, 100
    jmp  afterJ
caseB:
    mov  ax, 200
    jmp  afterJ
caseC:
    mov  ax, 300
afterJ:
    call WriteInt               ; 300
    ; 11. 暫存器間接 JMP
    mov  dx, target             ; afterJ2 的積木 IP
    mov  ax, 200
    jmp  dx
    mov  ax, 999                ; 跳過
afterJ2:
    call WriteInt               ; 200
    ; 12. 間接 CALL：CALL procs、CALL bx
    mov  ax, 5
    call procs
    call WriteInt               ; 15
    mov  bx, procs
    call bx
    call WriteInt               ; 25
    exit
main ENDP

; sum(a, b)：[bp+6] = a、[bp+4] = b，RET 4 清掉參數
sum PROC
    push bp
    mov  bp, sp
    mov  ax, [bp+6]
    add  ax, [bp+4]
    pop  bp
    ret  4
sum ENDP

addTen PROC
    add  ax, 10
    ret
addTen ENDP

END main
