	.text
	.def	@feat.00;
	.scl	3;
	.type	0;
	.endef
	.globl	@feat.00
.set @feat.00, 0
	.file	"main.elz"
	.def	"str::size";
	.scl	2;
	.type	32;
	.endef
	.globl	"str::size"
	.p2align	4, 0x90
"str::size":
.seh_proc "str::size"
	subq	$24, %rsp
	.seh_stackalloc 24
	.seh_endprologue
	movq	%rcx, 16(%rsp)
	movq	$0, 8(%rsp)
	movzbl	(%rcx), %eax
	movb	%al, 7(%rsp)
	cmpb	$0, 7(%rsp)
	je	.LBB0_3
	.p2align	4, 0x90
.LBB0_2:
	movq	16(%rsp), %rax
	movq	8(%rsp), %rcx
	movzbl	(%rax,%rcx), %eax
	movb	%al, 7(%rsp)
	incq	%rcx
	movq	%rcx, 8(%rsp)
	cmpb	$0, 7(%rsp)
	jne	.LBB0_2
.LBB0_3:
	cvtsi2sdq	8(%rsp), %xmm0
	xorpd	%xmm1, %xmm1
	ucomisd	%xmm1, %xmm0
	jbe	.LBB0_5
	movq	8(%rsp), %rax
	decq	%rax
	retq
	jmp	.LBB0_6
.LBB0_5:
	xorl	%eax, %eax
	addq	$24, %rsp
	retq
.LBB0_6:
	xorl	%eax, %eax
	addq	$24, %rsp
	retq
	.seh_endproc

	.def	"String::new";
	.scl	2;
	.type	32;
	.endef
	.globl	"String::new"
	.p2align	4, 0x90
"String::new":
.seh_proc "String::new"
	subq	$56, %rsp
	.seh_stackalloc 56
	.seh_endprologue
	movl	$1024, 40(%rsp)
	movl	$1024, %ecx
	callq	malloc
	movq	%rax, %rcx
	movq	%rax, 48(%rsp)
	movl	$0, 32(%rsp)
	movq	40(%rsp), %rdx
	movq	32(%rsp), %rax
	addq	$56, %rsp
	retq
	.seh_endproc

	.def	"String::get";
	.scl	2;
	.type	32;
	.endef
	.globl	"String::get"
	.p2align	4, 0x90
"String::get":
.seh_proc "String::get"
	subq	$120, %rsp
	.seh_stackalloc 120
	.seh_endprologue
	movq	%rcx, 48(%rsp)
	callq	"str::size"
	leaq	1(%rax), %rcx
	movq	%rcx, 40(%rsp)
	leaq	(%rax,%rax), %rcx
	addq	$2, %rcx
	movq	%rcx, 56(%rsp)
	callq	malloc
	movq	%rax, 64(%rsp)
	testq	%rax, %rax
	jne	.LBB2_2
	leaq	.Lconst.str(%rip), %rcx
	callq	Println
	movl	$1, %ecx
	callq	exit
.LBB2_2:
	movq	56(%rsp), %rax
	movq	%rax, 104(%rsp)
	movq	64(%rsp), %rcx
	movq	%rcx, 112(%rsp)
	movq	40(%rsp), %rax
	decq	%rax
	movq	%rax, 96(%rsp)
	movq	96(%rsp), %rax
	movq	104(%rsp), %rdx
	movq	%rcx, 88(%rsp)
	movq	%rax, 72(%rsp)
	movq	%rdx, 80(%rsp)
	movq	48(%rsp), %rdx
	movl	40(%rsp), %r8d
	decl	%r8d
	callq	memcpy
	movq	72(%rsp), %rax
	movq	80(%rsp), %rdx
	movq	88(%rsp), %rcx
	addq	$120, %rsp
	retq
	.seh_endproc

	.def	"String::data";
	.scl	2;
	.type	32;
	.endef
	.globl	"String::data"
	.p2align	4, 0x90
"String::data":
.seh_proc "String::data"
	subq	$72, %rsp
	.seh_stackalloc 72
	.seh_endprologue
	movq	%r8, 64(%rsp)
	movq	%rdx, 56(%rsp)
	movq	%rcx, 48(%rsp)
	incl	%ecx
	callq	malloc
	movq	%rax, 40(%rsp)
	movq	64(%rsp), %rdx
	movl	48(%rsp), %r8d
	movq	%rax, %rcx
	callq	memcpy
	movq	40(%rsp), %rax
	movq	48(%rsp), %rcx
	movl	$0, 1(%rcx,%rax)
	movq	40(%rsp), %rax
	addq	$72, %rsp
	retq
	.seh_endproc

	.def	"String::size";
	.scl	2;
	.type	32;
	.endef
	.globl	"String::size"
	.p2align	4, 0x90
"String::size":
.seh_proc "String::size"
	subq	$24, %rsp
	.seh_stackalloc 24
	.seh_endprologue
	movq	%rcx, %rax
	movq	%r8, 16(%rsp)
	movq	%rdx, 8(%rsp)
	movq	%rcx, (%rsp)
	addq	$24, %rsp
	retq
	.seh_endproc

	.def	"String::assign";
	.scl	2;
	.type	32;
	.endef
	.globl	"String::assign"
	.p2align	4, 0x90
"String::assign":
.seh_proc "String::assign"
	pushq	%rsi
	.seh_pushreg %rsi
	pushq	%rdi
	.seh_pushreg %rdi
	pushq	%rbx
	.seh_pushreg %rbx
	subq	$64, %rsp
	.seh_stackalloc 64
	movaps	%xmm6, 48(%rsp)
	.seh_savexmm %xmm6, 48
	.seh_endprologue
	movq	%rcx, %rsi
	movq	%rcx, 32(%rsp)
	movq	%rdx, 40(%rsp)
	testq	%rcx, %rcx
	jne	.LBB5_2
	leaq	.Lzerodivcheck.msg(%rip), %rcx
	callq	printf
	movl	$1, %ecx
	callq	exit
.LBB5_2:
	movq	40(%rsp), %rcx
	xorps	%xmm6, %xmm6
	cvtsi2sdq	8(%rsi), %xmm6
	callq	"str::size"
	incq	%rax
	cvtsi2sd	%rax, %xmm0
	ucomisd	%xmm6, %xmm0
	jb	.LBB5_15
	movq	32(%rsp), %rsi
	testq	%rsi, %rsi
	jne	.LBB5_5
	leaq	.Lzerodivcheck.msg.4(%rip), %rcx
	callq	printf
	movl	$1, %ecx
	callq	exit
.LBB5_5:
	movq	40(%rsp), %rcx
	callq	"str::size"
	addq	$2, %rax
	movq	%rax, 8(%rsi)
	movq	32(%rsp), %rdi
	testq	%rdi, %rdi
	jne	.LBB5_7
	leaq	.Lzerodivcheck.msg.5(%rip), %rcx
	callq	printf
	movl	$1, %ecx
	callq	exit
.LBB5_7:
	movq	32(%rsp), %rsi
	testq	%rsi, %rsi
	jne	.LBB5_9
	leaq	.Lzerodivcheck.msg.6(%rip), %rcx
	callq	printf
	movl	$1, %ecx
	callq	exit
.LBB5_9:
	movq	16(%rsi), %rsi
	movq	32(%rsp), %rbx
	testq	%rbx, %rbx
	jne	.LBB5_11
	leaq	.Lzerodivcheck.msg.7(%rip), %rcx
	callq	printf
	movl	$1, %ecx
	callq	exit
.LBB5_11:
	movq	8(%rbx), %rdx
	movq	%rsi, %rcx
	callq	realloc
	movq	%rax, 16(%rdi)
	movq	32(%rsp), %rsi
	testq	%rsi, %rsi
	je	.LBB5_12
	cmpq	$0, 16(%rsi)
	je	.LBB5_14
.LBB5_15:
	movq	32(%rsp), %rsi
	testq	%rsi, %rsi
	jne	.LBB5_17
	leaq	.Lzerodivcheck.msg.10(%rip), %rcx
	callq	printf
	movl	$1, %ecx
	callq	exit
.LBB5_17:
	movq	16(%rsi), %rsi
	movq	40(%rsp), %rdi
	movq	%rdi, %rcx
	callq	"str::size"
	movq	%rsi, %rcx
	movq	%rdi, %rdx
	movl	%eax, %r8d
	callq	memcpy
	movq	32(%rsp), %rsi
	testq	%rsi, %rsi
	jne	.LBB5_19
	leaq	.Lzerodivcheck.msg.11(%rip), %rcx
	callq	printf
	movl	$1, %ecx
	callq	exit
.LBB5_19:
	movq	40(%rsp), %rcx
	callq	"str::size"
	movq	%rax, (%rsi)
	movaps	48(%rsp), %xmm6
	addq	$64, %rsp
	popq	%rbx
	popq	%rdi
	popq	%rsi
	retq
.LBB5_12:
	leaq	.Lzerodivcheck.msg.8(%rip), %rcx
	callq	printf
	movl	$1, %ecx
	callq	exit
	cmpq	$0, 16(%rsi)
	jne	.LBB5_15
.LBB5_14:
	leaq	.Lconst.str.9(%rip), %rcx
	callq	Println
	movl	$1, %ecx
	callq	exit
	jmp	.LBB5_15
	.seh_endproc

	.def	"String::__destroy__";
	.scl	2;
	.type	32;
	.endef
	.globl	"String::__destroy__"
	.p2align	4, 0x90
"String::__destroy__":
.seh_proc "String::__destroy__"
	pushq	%rsi
	.seh_pushreg %rsi
	subq	$48, %rsp
	.seh_stackalloc 48
	.seh_endprologue
	movq	%rcx, %rsi
	movq	%rcx, 40(%rsp)
	testq	%rcx, %rcx
	jne	.LBB6_2
	leaq	.Lzerodivcheck.msg.12(%rip), %rcx
	callq	printf
	movl	$1, %ecx
	callq	exit
.LBB6_2:
	movq	16(%rsi), %rcx
	callq	free
	nop
	addq	$48, %rsp
	popq	%rsi
	retq
	.seh_endproc

	.def	main;
	.scl	2;
	.type	32;
	.endef
	.globl	main
	.p2align	4, 0x90
main:
.seh_proc main
	pushq	%rbp
	.seh_pushreg %rbp
	subq	$32, %rsp
	.seh_stackalloc 32
	leaq	32(%rsp), %rbp
	.seh_setframe %rbp, 32
	.seh_endprologue
	callq	__main
	leaq	.Lconst.str.13(%rip), %r8
	movl	$1280, %ecx
	movl	$720, %edx
	callq	InitWindow
	leaq	.Lconst.str.14(%rip), %rcx
	callq	Println
	callq	InitGame
	movl	$60, %ecx
	callq	SetTargetFPS
	.p2align	4, 0x90
.LBB7_1:
	callq	WindowShouldClose
	testb	$1, %al
	jne	.LBB7_3
	callq	UpdateDrawFrame
	jmp	.LBB7_1
.LBB7_3:
	leaq	.Lconst.str.15(%rip), %rcx
	callq	Println
	callq	UnloadGame
	callq	CloseWindow
	xorl	%eax, %eax
	addq	$32, %rsp
	popq	%rbp
	retq
	.seh_endproc

	.section	.rdata,"dr"
.Lconst.str:
	.asciz	"[ESL:String] Failed to allocate memory for the String"

.Lzerodivcheck.msg:
	.asciz	"[ELIZ] PANIC! The program panicked at import/ESL/String.elz:72:8\n  NullPointerError: Attempt to dereference a null pointer\n"

.Lzerodivcheck.msg.4:
	.asciz	"[ELIZ] PANIC! The program panicked at import/ESL/String.elz:73:9\n  NullPointerError: Attempt to dereference a null pointer\n"

.Lzerodivcheck.msg.5:
	.asciz	"[ELIZ] PANIC! The program panicked at import/ESL/String.elz:74:9\n  NullPointerError: Attempt to dereference a null pointer\n"

.Lzerodivcheck.msg.6:
	.asciz	"[ELIZ] PANIC! The program panicked at import/ESL/String.elz:74:32\n  NullPointerError: Attempt to dereference a null pointer\n"

.Lzerodivcheck.msg.7:
	.asciz	"[ELIZ] PANIC! The program panicked at import/ESL/String.elz:74:46\n  NullPointerError: Attempt to dereference a null pointer\n"

.Lzerodivcheck.msg.8:
	.asciz	"[ELIZ] PANIC! The program panicked at import/ESL/String.elz:76:12\n  NullPointerError: Attempt to dereference a null pointer\n"

.Lconst.str.9:
	.asciz	"[ESL:String] Failed to reallocate memory for the String"

.Lzerodivcheck.msg.10:
	.asciz	"[ELIZ] PANIC! The program panicked at import/ESL/String.elz:82:12\n  NullPointerError: Attempt to dereference a null pointer\n"

.Lzerodivcheck.msg.11:
	.asciz	"[ELIZ] PANIC! The program panicked at import/ESL/String.elz:83:5\n  NullPointerError: Attempt to dereference a null pointer\n"

.Lzerodivcheck.msg.12:
	.asciz	"[ELIZ] PANIC! The program panicked at import/ESL/String.elz:87:10\n  NullPointerError: Attempt to dereference a null pointer\n"

.Lconst.str.13:
	.asciz	"Snake in Eliz"

.Lconst.str.14:
	.asciz	"[Eliz] Window initialized successfully!"

.Lconst.str.15:
	.asciz	"[Eliz] Game closed."

