; dev/signed-ranking - Signed Ranking:
; signed max / min with JG / JL, signed
; halving with SAR
main PROC
    ; step onto the input port
    call Forward
    call ReadInt
    mov  bx, ax             ; BX = max
    mov  dx, ax             ; DX = min
next:
    call ReadInt
    jc   report
    cmp  ax, bx
    jle  notMax  ; signed compare
    mov  bx, ax
notMax:
    cmp  ax, dx
    jge  next
    mov  dx, ax
    jmp  next
report:
    mov  cx, 3
walk:
    call Forward
    loop walk
    call TurnRight
    call Forward
    call Forward  ; on the output port
    mov  ax, bx
    call WriteInt           ; max
    mov  ax, dx
    call WriteInt           ; min
    add  ax, bx
    ; keeps the sign: -15 -> -8
    sar  ax, 1
    call WriteInt
    exit
main ENDP
