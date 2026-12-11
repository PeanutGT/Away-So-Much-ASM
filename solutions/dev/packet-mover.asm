; dev/packet-mover - Packet Mover: once on a belt, stop walking. Let it carry you onto the slot
; (the tile ahead turns into a wall), then drop.
; Scanning while walking fails: one clock after you see the slot, the belt pushes you
; onto it, and the next Forward hits the wall.
.data
done WORD 0             ; packets delivered so far

.code
main PROC
    call Forward            ; step onto the first packet
next:
    call Pick
    call Forward            ; step onto the belt
ride:
    call Scan
    cmp  ax, 1              ; wall ahead = we are on the slot
    jne  ride
    call Drop
    inc  done
    cmp  done, 3
    jae  finish
    cmp  done, 1
    jne  fromLeft
    call TurnRight          ; belt 1 runs right; walk down to belt 2 (runs left)
    call Forward
    call Forward
    call TurnRight
    jmp  next
fromLeft:
    call TurnLeft           ; belt 2 runs left; walk down to belt 3 (runs right)
    call Forward
    call Forward
    call TurnLeft
    jmp  next
finish:
    exit
main ENDP
