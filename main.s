	.text
	.file	"main.elz"
	.globl	eliz.init.globals
	.p2align	4, 0x90
	.type	eliz.init.globals,@function
eliz.init.globals:
	.cfi_startproc
	retq
.Lfunc_end0:
	.size	eliz.init.globals, .Lfunc_end0-eliz.init.globals
	.cfi_endproc

	.globl	eliz.panic
	.p2align	4, 0x90
	.type	eliz.panic,@function
eliz.panic:
	.cfi_startproc
	pushq	%rbx
	.cfi_def_cfa_offset 16
	.cfi_offset %rbx, -16
	movq	%rsi, %rax
	movl	%edi, %ebx
	leaq	.L__panic.base.text(%rip), %rdi
	movq	%rdx, %rsi
	movq	%rax, %rdx
	movl	%ebx, %ecx
	xorl	%eax, %eax
	callq	printf@PLT
	movl	%ebx, %edi
	callq	exit@PLT
	popq	%rbx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end1:
	.size	eliz.panic, .Lfunc_end1-eliz.panic
	.cfi_endproc

	.globl	"Point::new"
	.p2align	4, 0x90
	.type	"Point::new",@function
"Point::new":
	.cfi_startproc
	movl	%edi, %eax
	movl	%edi, -8(%rsp)
	movl	%esi, -4(%rsp)
	movl	%edi, -16(%rsp)
	movl	%edi, -12(%rsp)
	movl	%edi, %edx
	retq
.Lfunc_end2:
	.size	"Point::new", .Lfunc_end2-"Point::new"
	.cfi_endproc

	.globl	main
	.p2align	4, 0x90
	.type	main,@function
main:
.Lmain$local:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	callq	eliz.init.globals@PLT
	movl	$12, %edi
	movl	$14, %esi
	callq	"Point::new"@PLT
	movl	%edx, 4(%rsp)
	movl	%eax, (%rsp)
	leaq	.Lconst.str(%rip), %rdi
	movq	%rsp, %rsi
	movb	$0, %al
	callq	Println@PLT
	xorl	%eax, %eax
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end3:
	.size	main, .Lfunc_end3-main
	.cfi_endproc

	.type	.L__panic.base.text,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.L__panic.base.text:
	.asciz	"[ELIZ] PANIC! The Program panicked at %s:\n  %s\n-- Exiting with code: %d\n"
	.size	.L__panic.base.text, 73

	.type	.Lconst.str,@object
.Lconst.str:
	.asciz	"{p}"
	.size	.Lconst.str, 4

	.section	".note.GNU-stack","",@progbits
