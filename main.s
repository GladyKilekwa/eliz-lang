	.text
	.file	"main.elz"
	.globl	main
	.p2align	4, 0x90
	.type	main,@function
main:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	leaq	40(%rsp), %rdi
	callq	"new<i32>"@PLT
	movq	64(%rsp), %rcx
	movq	56(%rsp), %rdx
	movq	40(%rsp), %rdi
	movq	48(%rsp), %rsi
	movl	$90, %r8d
	callq	"push<i32>"@PLT
	leaq	8(%rsp), %rdi
	callq	"new<i32>"@PLT
	movq	32(%rsp), %rcx
	movq	24(%rsp), %rdx
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	xorl	%r8d, %r8d
	callq	"at<i32>"@PLT
	leaq	.Lconst.str(%rip), %rdi
	movl	%eax, %esi
	xorl	%eax, %eax
	callq	Println@PLT
	xorl	%eax, %eax
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	main, .Lfunc_end0-main
	.cfi_endproc

	.globl	"push<i32>"
	.p2align	4, 0x90
	.type	"push<i32>",@function
"push<i32>":
	.cfi_startproc
	movq	%rcx, -8(%rsp)
	movq	%rdx, -16(%rsp)
	movq	%rsi, -24(%rsp)
	movq	%rdi, -32(%rsp)
	movl	%r8d, -36(%rsp)
	movl	%r8d, (%rdi,%rsi,4)
	addq	$1, -24(%rsp)
	retq
.Lfunc_end1:
	.size	"push<i32>", .Lfunc_end1-"push<i32>"
	.cfi_endproc

	.globl	"new<i32>"
	.p2align	4, 0x90
	.type	"new<i32>",@function
"new<i32>":
	.cfi_startproc
	pushq	%rbx
	.cfi_def_cfa_offset 16
	subq	$64, %rsp
	.cfi_def_cfa_offset 80
	.cfi_offset %rbx, -16
	movq	%rdi, %rbx
	movl	$2048, %edi
	callq	malloc@PLT
	movq	%rax, (%rsp)
	movl	$0, 16(%rsp)
	movl	$512, 24(%rsp)
	movl	$0, 8(%rsp)
	movups	16(%rsp), %xmm0
	movups	(%rsp), %xmm1
	movups	%xmm1, (%rbx)
	movups	%xmm0, 16(%rbx)
	movq	%rbx, %rax
	addq	$64, %rsp
	.cfi_def_cfa_offset 16
	popq	%rbx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end2:
	.size	"new<i32>", .Lfunc_end2-"new<i32>"
	.cfi_endproc

	.globl	"at<i32>"
	.p2align	4, 0x90
	.type	"at<i32>",@function
"at<i32>":
	.cfi_startproc
	movq	%rcx, -16(%rsp)
	movq	%rdx, -24(%rsp)
	movq	%rsi, -32(%rsp)
	movq	%rdi, -40(%rsp)
	movq	%r8, -8(%rsp)
	movl	(%rdi,%r8,4), %eax
	retq
.Lfunc_end3:
	.size	"at<i32>", .Lfunc_end3-"at<i32>"
	.cfi_endproc

	.type	.Lconst.str,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lconst.str:
	.asciz	"{d}"
	.size	.Lconst.str, 4

	.section	".note.GNU-stack","",@progbits
