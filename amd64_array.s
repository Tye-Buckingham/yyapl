	.file 1 "./benchmark/array/array.yyapl"

	.globl _start
	.section .data
errno:
	.quad 0


	.section .text

.equ array_add_c, -1

array_add:
	enter $8, $0
# label array_add, (null)
# [==] %rsi, $0
# [je] Lfalse_0, 
# = %rsi, $0
	movq $0, %rsi
# = %rsi, $1
	movq $1, %rsi
# + %rsi, $0
	addq $0, %rsi
# [==] %dl, $0
# [je] Lfalse_0, 
# = %dl, $0
	movb $0, %dl
# = %dl, 0(%rdi)
	movb 0(%rdi), %dl
# + %dl, (%rdi, %rsi, 1)
	addb (%rdi, %rsi, 1), %dl
# = array_add_c(%rbp), %dl
	movb %dl, array_add_c(%rbp)
# [==] %rdx, $0
# [je] Lfalse_0, 
# = %rdx, $0
	movq $0, %rdx
# = %rdx, $1
	movq $1, %rdx
# [==] %cl, $0
# [je] Lfalse_0, 
# = %cl, $0
	movb $0, %cl
# = %cl, $16
	movb $16, %cl
# = (%rdi, %rdx, 1), %cl
	movb %cl, (%rdi, %rdx, 1)
# [==] array_add_c(%rbp), $0
# [je] Lfalse_0, 
# = %cl, $0
	movb $0, %cl
# = %cl, array_add_c(%rbp)
	movb array_add_c(%rbp), %cl
# = %al, %cl
	movb %cl, %al
	leave
	ret

.equ _start_d, -1
.equ _start_a, -3

_start:
	enter $8, $0
# [==] %dil, $0
# [je] Lfalse_0, 
# = %dil, $0
	movb $0, %dil
# = %dil, $17
	movb $17, %dil
# = _start_a(%rbp), %dil
	movb %dil, _start_a(%rbp)
# [==] %dil, $0
# [je] Lfalse_0, 
# = %dil, $0
	movb $0, %dil
# = %dil, $1
	movb $1, %dil
# = _start_a+1(%rbp), %dil
	movb %dil, _start_a+1(%rbp)
# =& %rdi, _start_a(%rbp)
	leaq _start_a(%rbp), %r9
	movq %r9, %rdi
# call array_add, (null)
	call array_add
# = _start_d(%rbp), %al
	movb %al, _start_d(%rbp)
# [==] %rdi, $0
# [je] Lfalse_0, 
# = %rdi, $0
	movq $0, %rdi
# = %rdi, $0
	movq $0, %rdi
# [==] %sil, $0
# [je] Lfalse_0, 
# = %sil, $0
	movb $0, %sil
# = %sil, _start_a(%rbp, %rdi, 1)
	movb _start_a(%rbp, %rdi, 1), %sil
# + %sil, _start_d(%rbp)
	addb _start_d(%rbp), %sil
# = %al, %sil
	movb %sil, %al
	movq %rax, %rdi
	movq $60, %rax
	syscall
