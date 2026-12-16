; user/mapped-door - Mapped Door: write
; the gate's memory address to open it
main PROC
    mov  WORD PTR [0380h], 1   ; open H
walk:
    call Scan
    cmp  ax, 5      ; CPU socket ahead?
    je   last
    call Forward
    jmp  walk
last:
    call Forward
    exit
main ENDP
