
_async_stack_create:
	xor %rdi, %rdi            # addr = NULL
	mov $4096, %rsi           # length
	mov $3, %rdx              # PROT_READ | PROT_WRITE
	mov $0x22, %r10           # MAP_PRIVATE | MAP_ANONYMOUS
	mov $-1, %r8              # fd = -1  (REQUIRED)
	xor %r9, %r9              # offset = 0
	mov $9, %rax              # SYS_mmap
	syscall
	ret



	# ------------------------------------------------------------
	# void _async_thread_create(fn, arg, &ctid)
	# rdi = (void*) -> fn -> (void)
	# rsi = arg (void*)
	# rdx = &ctid
	# ------------------------------------------------------------
.globl _async_thread_create
_async_thread_create:
	enter $32, $0

	# save fn and arg
	movq %rdi, -8(%rbp)
	movq %rsi, -16(%rbp)
	movq %rdx, -24(%rbp)

	call _async_stack_create      # rax = stack base

	movq -8(%rbp), %rdi
	movq -16(%rbp), %rsi
	movq -24(%rbp), %rdx

	lea 4096(%rax), %rsi          # child stack top

	# push onto child stack
	sub $8, %rsi
	mov -16(%rbp), %rax      # arg
	mov %rax, (%rsi)

	sub $8, %rsi
	mov -8(%rbp), %rax       # fn
	mov %rax, (%rsi)

	# clone syscall
	mov $56, %rax                 # SYS_clone
	mov $0x00010F00, %rdi         # thread flags
	# rsi = child stack
	mov %rdx, %r10                # ctid = &ctid
	xor %rdx, %rdx                # ptid = NULL
	xor %r8, %r8                  # tls = NULL
	syscall

	test %rax, %rax
	jne .parent

	.child:
	pop %rdi
	pop %rsi
	call *%rdi
	movq $1, (%r10)

	mov $201, %rax       # SYS_futex
	mov %r10, %rdi       # uaddr = &ctid
	mov $1, %rsi         # FUTEX_WAKE
	xor %rdx, %rdx       # wake 1 thread
	xor %r10, %r10
	xor %r8, %r8
	xor %r9, %r9
	syscall

	mov $60, %rax                 # SYS_exit
	xor %rdi, %rdi
	syscall

	.parent:
	leave
	ret
