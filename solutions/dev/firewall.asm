; dev/firewall - Firewall: step on the switch to open the gate, then wait beside the virus
; corridor: first until a virus passes (LOOPNZ), then until it leaves (LOOPZ), then run.
main PROC
    mov  cx, 7
walk:
    call Forward            ; walks over the switch (W); the gate (D) opens
    loop walk               ; stop beside the virus corridor at (9,5)
    mov  cx, 100
seek:
    call Scan
    cmp  ax, 15             ; virus ahead?
    loopnz seek             ; not yet: keep waiting
    mov  cx, 100
pass:
    call Scan
    cmp  ax, 15
    loopz pass              ; virus still ahead: keep waiting
    call Forward            ; it just left: cross now, no spare clocks
    call Forward
    call Forward
    call Forward
    exit
main ENDP
