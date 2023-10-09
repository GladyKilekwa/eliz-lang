	.text
	.file	"main.elz"
	.globl	"RawPtr::new"
	.p2align	4, 0x90
	.type	"RawPtr::new",@function
"RawPtr::new":
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movl	$100, %edi
	callq	malloc@PLT
	movq	%rax, 8(%rsp)
	movl	$0, 16(%rsp)
	movq	16(%rsp), %rdx
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	"RawPtr::new", .Lfunc_end0-"RawPtr::new"
	.cfi_endproc

	.globl	"RawPtr::__destroy__"
	.p2align	4, 0x90
	.type	"RawPtr::__destroy__",@function
"RawPtr::__destroy__":
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdi, (%rsp)
	cmpq	$0, (%rdi)
	je	.LBB1_2
	movq	(%rsp), %rax
	movq	(%rax), %rdi
	callq	free@PLT
.LBB1_2:
	popq	%rax
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end1:
	.size	"RawPtr::__destroy__", .Lfunc_end1-"RawPtr::__destroy__"
	.cfi_endproc

	.globl	main
	.p2align	4, 0x90
	.type	main,@function
main:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	callq	"RawPtr::new"@PLT
	movq	%rax, 8(%rsp)
	movq	%rdx, 16(%rsp)
	leaq	8(%rsp), %rdi
	callq	"RawPtr::__destroy__"@PLT
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end2:
	.size	main, .Lfunc_end2-main
	.cfi_endproc

	.section	".note.GNU-stack","",@progbits
