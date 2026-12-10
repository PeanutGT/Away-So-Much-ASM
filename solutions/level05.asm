; Level 5 — Packet Mover：站上輸送帶就不要自己走，等它把你送到插槽（前面變成牆）再放
; 邊走邊 Scan 會出事：看到插槽的下一個時脈，輸送帶就把你推上插槽，再 Forward 就撞牆
.data
done WORD 0             ; 已經放好的封包數

.code
main PROC
    call Forward            ; 站上第一個封包
next:
    call Pick
    call Forward            ; 站上輸送帶
ride:
    call Scan
    cmp  ax, 1              ; 前面是牆 = 已經被送到插槽上
    jne  ride
    call Drop
    inc  done
    cmp  done, 3
    jae  finish
    cmp  done, 1
    jne  fromLeft
    call TurnRight          ; 第 1 條往右，放完往下走到第 2 條（往左）
    call Forward
    call Forward
    call TurnRight
    jmp  next
fromLeft:
    call TurnLeft           ; 第 2 條往左，放完往下走到第 3 條（往右）
    call Forward
    call Forward
    call TurnLeft
    jmp  next
finish:
    exit
main ENDP
