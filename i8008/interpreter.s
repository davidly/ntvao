; Intel 8008 instruction interpreter for a 32 KiB Apple-1.
.setcpu "6502"

KBD     = $D010
KBDCR   = $D011
DSP     = $D012
DSPCR   = $D013
ECHO    = $FFEF
MONITOR = $FF1F

.segment "ZEROPAGE"
pc:         .res 2          ; host pointer into $4000-$7FFF
mem:        .res 2          ; translated guest H:L
vector:     .res 2
reg:        .res 7           ; A, B, C, D, E, H, L
stack_lo:   .res 8
stack_hi:   .res 8
slot:       .res 1
carry:      .res 1           ; 8008 borrow for subtraction
szp:        .res 1           ; Z, S, P in bits 1, 2, 3
opcode:     .res 1
result:     .res 1
operand:    .res 1
target:     .res 2
key_ready:  .res 1
clear_end:

.segment "CODE"
start:
    cld
    lda #0
    ldx #clear_end-pc-1
clear_state:
    sta pc,x
    dex
    bpl clear_state
    ldx #7
    lda #$40
init_stack:
    sta stack_hi,x
    dex
    bpl init_stack
    lda guest_entry
    sta pc
    lda guest_entry+1
    ora #$40
    sta pc+1

    ; Select the PIA data direction registers, then configure console I/O.
    lda #0
    sta KBDCR
    sta DSPCR
    sta KBD
    lda #$7F
    sta DSP
    lda #$A7
    sta KBDCR
    sta DSPCR

next:
    jsr fetch
    sta opcode
    bmi high_group
    cmp #$40
    bcs jump_group
    and #7
    tax
    lda misc_lo,x
    sta vector
    lda misc_hi,x
    sta vector+1
    jmp (vector)

high_group:
    and #7
    tax
    jsr read_reg
    bit opcode
    bvs load_register
    jmp alu                    ; $80-$BF
load_register:
    ldx opcode                 ; $C0-$FF
    cpx #$FF
    bne move_register
    jmp halt
move_register:
    pha
    txa
    lsr
    lsr
    lsr
    and #7
    tax
    pla
    jsr write_reg
    jmp next

jump_group:
    lsr
    bcs port_io
    jsr fetch
    sta target
    jsr fetch
    and #$3F
    ora #$40
    sta target+1
    lda opcode
    and #4
    bne take_branch
    jsr condition
    bne next
take_branch:
    lda opcode
    and #2
    beq set_target
    jsr push_pc
set_target:
    lda target
    sta pc
    lda target+1
    sta pc+1
    jmp next

port_io:
    and #31
    cmp #8
    bcs output
    cmp input_port
    beq input
    cmp status_port
    bne no_input
    lda key_ready
    bne store_input
    lda KBDCR
    and #$80
    sta key_ready
    jmp store_input
no_input:
    lda #$FF
    bne store_input
input:
    lda key_ready
    bne read_key
wait_key:
    bit KBDCR
    bpl wait_key
read_key:
    lda #0
    sta key_ready
    lda KBD
    ora #$80
store_input:
    sta reg
    jmp next
output:
    cmp output_port
    bne skip_output
    lda reg
    and #$7F
    cmp #$0A
    bne send_output
    lda #$0D
send_output:
    jsr ECHO
skip_output:
    jmp next

halt:
    jmp MONITOR

invalid:
    ldx #0
invalid_message:
    lda fault_text,x
    beq halt
    jsr ECHO
    inx
    bne invalid_message
fault_text:
    .byte $0D,"INVALID 8008 OPCODE",$0D,0

; A pointer contains the host high byte (guest high byte OR $40).
fetch:
    ldy #0
    lda (pc),y
    inc pc
    bne fetched
    inc pc+1
    bpl fetched
    ldy #$40
    sty pc+1
fetched:
    ora #0                     ; caller dispatches on the fetched byte
    rts

address_hl:
    lda reg+6
    sta mem
    lda reg+5
    and #$3F
    ora #$40
    sta mem+1
    ldy #0
    rts
read_reg:
    cpx #7
    beq read_memory
    lda reg,x
    rts
read_memory:
    jsr address_hl
    lda (mem),y
    rts
write_reg:
    cpx #7
    beq write_memory
    sta reg,x
    rts
write_memory:
    pha
    jsr address_hl
    pla
    sta (mem),y
    rts

; The hardware stack is eight circular PC slots, including the active PC.
save_pc:
    ldx slot
    lda pc
    sta stack_lo,x
    lda pc+1
    sta stack_hi,x
    rts
push_pc:
    jsr save_pc
    inx
    txa
    and #7
    sta slot
    rts
return_conditional:
    jsr condition
    bne return_not_taken
return:
    jsr save_pc
    dex
    txa
    and #7
    sta slot
    tax
    lda stack_lo,x
    sta pc
    lda stack_hi,x
    sta pc+1
return_not_taken:
    jmp next
restart:
    jsr push_pc
    lda opcode
    and #$38
    sta pc
    lda #$40
    sta pc+1
    jmp next

condition:
    lda opcode
    lsr
    lsr
    lsr
    and #7
    tax
    lda szp
    ora carry
    eor condition_expected,x
    and condition_mask,x
    rts
condition_mask:
    .byte 1,2,4,8,1,2,4,8
condition_expected:
    .byte 0,0,0,0,1,2,4,8

inc_dec:
    lda opcode
    lsr
    lsr
    lsr
    tax
    bne check_inc_reg
    jmp halt
check_inc_reg:
    cpx #7
    bne valid_inc_reg
    jmp invalid
valid_inc_reg:
    lda opcode
    lsr
    bcs decrement
    inc reg,x
    jmp step_flags
decrement:
    dec reg,x
step_flags:
    lda reg,x
    jsr set_szp
    jmp next

rotate:
    lda opcode
    cmp #$22
    bcc valid_rotate
    jmp invalid
valid_rotate:
    and #$10
    bne through_carry
    lda opcode
    and #8
    bne circular_right
    lda reg
    asl
    rol reg
    jmp rotated
circular_right:
    lda reg
    lsr
    ror reg
    jmp rotated
through_carry:
    lda opcode
    and #8
    bne through_right
    lsr carry
    rol reg
    jmp rotated
through_right:
    lsr carry
    ror reg
rotated:
    lda #0
    rol
    sta carry
    jmp next

load_immediate:
    lda opcode
    lsr
    lsr
    lsr
    tax
    jsr fetch
    jsr write_reg
    jmp next

alu_immediate:
    jsr fetch
alu:
    sta operand
    lda opcode
    lsr
    lsr
    lsr
    and #7
    tax
    lda alu_lo,x
    sta vector
    lda alu_hi,x
    sta vector+1
    lda reg
    jmp (vector)

adc_guest:
    lsr carry
    jmp do_add
add_guest:
    clc
do_add:
    adc operand
    jmp save_carry
sbb_guest:
    lda carry
    eor #1
    lsr
    lda reg
    jmp do_sub
sub_guest:
    sec
do_sub:
    sbc operand
sub_result:
    sta result
    lda #0
    bcs store_carry
    lda #1
    bne store_carry
cmp_guest:
    sec
    sbc operand
    jmp sub_result
and_guest:
    and operand
    jmp logical_result
xor_guest:
    eor operand
    jmp logical_result
or_guest:
    ora operand
logical_result:
    clc
save_carry:
    sta result
    lda #0
    rol
store_carry:
    sta carry
    lda result
    cpx #7
    beq compare_flags
    sta reg
compare_flags:
    jsr set_szp
    jmp next

set_szp:
    sta result
    cmp #0
    beq zero_flags
    lda #0
    bit result
    bpl sign_ready
    lda #4
sign_ready:
    sta szp
    lda result
    lsr
    lsr
    lsr
    lsr
    eor result
    and #$0F
    tay
    lda parity,y
    ora szp
    sta szp
    rts
zero_flags:
    lda #10
    sta szp
    rts
parity:
    .byte 8,0,0,8,0,8,8,0,0,8,8,0,8,0,0,8

misc_lo:
    .lobytes inc_dec,inc_dec,rotate,return_conditional,alu_immediate,restart,load_immediate,return
misc_hi:
    .hibytes inc_dec,inc_dec,rotate,return_conditional,alu_immediate,restart,load_immediate,return
alu_lo:
    .lobytes add_guest,adc_guest,sub_guest,sbb_guest,and_guest,xor_guest,or_guest,cmp_guest
alu_hi:
    .hibytes add_guest,adc_guest,sub_guest,sbb_guest,and_guest,xor_guest,or_guest,cmp_guest

; The image builder fills these five bytes using the ld65 label file.
.export guest_entry, input_port, status_port, output_port
guest_entry:
    .word $0040
input_port:
    .byte 2
status_port:
    .byte 1
output_port:
    .byte 10
