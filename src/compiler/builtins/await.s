.globl _await_all
_await_all:
	# rdi = count
	# rsi = table base
	enter $(16 + 16*8), $0
	movq %rdi, -8(%rbp)      # store count
	movq %rsi, -16(%rbp)  # store &ctid

	movq $0, -16-16*8(%rbp)         # tv_sec = 0 for first entry
	movq $100000000, -8-16*8(%rbp)  # tv_nsec = 100_000_000

._await_loop:
	cmpq $0, -8(%rbp)
	jle ._await_done

	mov -16(%rbp), %rdi     # pointer to child done flag
	movq (%rdi), %rax
	cmp $0, %rax
	jne ._await_skip         # skip wait if already done

.wait_futex:
	mov $202, %rax           # SYS_futex
	mov %rdi, %rdi           # uaddr
	mov $0, %rsi             # FUTEX_WAIT
	mov $0, %rdx             # expected value
	lea -24(%rbp), %r8       # pointer to timespec
	xor %r9, %r9
	syscall

	movq (%rdi), %rax
	cmp $0, %rax
	je .wait_futex  # loop until flag = 1


._await_skip:
	addq $8, -16(%rbp)       # next table entry
	decq -8(%rbp)
	jmp ._await_loop

._await_done:
	leave
	ret
