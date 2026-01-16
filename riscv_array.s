
	.globl _start
	.section .data

errno:
	.quad 0


	.section .text

.equ array_add_c, 1

array_add:
	addi sp, sp, -24
	sd ra, 16(sp)
	sd s0, 8(sp)
	mv s0, sp
# label array_add, x5
# [==] x7, 0
# [je] Lfalse_0, 
# = x7, 0
	li x7, 0
# = x7, 1
	li x7, 1
# + x7, 0
	addi x7, x7, 0
# [==] x28, 0
# [je] Lfalse_0, 
# = x28, 0
	li x28, 0
# = x5, 0(x6)
	ld x5, 0(x6)
# = x28, x5
	mv x28, x5
# = x5, (x6, x7, 1)
	ld x5, (x6, x7, 1)
# + x28, x5
	add x28, x28, x5
# = x5, x28
	mv x5, x28
# = array_add_c(sp), x5
	sd x5, array_add_c(sp)
# [==] x28, 0
# [je] Lfalse_0, 
# = x28, 0
	li x28, 0
# = x28, 1
	li x28, 1
# [==] x29, 0
# [je] Lfalse_0, 
# = x29, 0
	li x29, 0
# = x29, 16
	li x29, 16
# = x5, x29
	mv x5, x29
# = (x6, x28, 1), x5
	sd x5, (x6, x28, 1)
# = x5, 0
	li x5, 0
# [==] array_add_c(sp), x5
# [je] Lfalse_0, 
# = x29, 0
	li x29, 0
# = x5, array_add_c(sp)
	ld x5, array_add_c(sp)
# = x29, x5
	mv x29, x5
# = x10, x29
	mv x10, x29
	ld ra, 16(s0)
	ld s0, 8(s0)
	addi sp, sp, 24
	ret

.equ _start_d, 1
.equ _start_a, 3

_start:
	addi sp, sp, -24
	sd ra, 16(sp)
	sd s0, 8(sp)
	mv s0, sp
# [==] x6, 0
# [je] Lfalse_0, 
# = x6, 0
	li x6, 0
# = x6, 17
	li x6, 17
# = x5, x6
	mv x5, x6
# = _start_a(sp), x5
	sd x5, _start_a(sp)
# [==] x6, 0
# [je] Lfalse_0, 
# = x6, 0
	li x6, 0
# = x6, 1
	li x6, 1
# = x5, x6
	mv x5, x6
# = _start_a+1byte+1(sp), x5
	sd x5, _start_a+1byte+1(sp)
# =& x6, _start_a(sp)
	addi x6, sp, _start_a
# call array_add, (null)
	jal array_add
# = x5, x10
	mv x5, x10
# = _start_d(sp), x5
	sd x5, _start_d(sp)
# [==] x6, 0
# [je] Lfalse_0, 
# = x6, 0
	li x6, 0
# = x6, 0
	li x6, 0
# [==] x7, 0
# [je] Lfalse_0, 
# = x7, 0
	li x7, 0
# = x7, x6
	mv x7, x6
# = x5, _start_d(sp)
	ld x5, _start_d(sp)
# + x7, x5
	add x7, x7, x5
# = x10, x7
	mv x10, x7
	li a7, 93
	ecall
