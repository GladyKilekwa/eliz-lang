; This was an Eliz Program (powered by LLVM)
; Generated on 4/6/2024 at 23:11:6
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@__panic.base.text = private unnamed_addr constant [73 x i8] c"[ELIZ] PANIC! The Program panicked at %s:\0A  %s\0A-- Exiting with code: %d\0A\00", align 1
@const.str = private unnamed_addr constant [4 x i8] c"{d}\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

define void @eliz.init.globals() {
entry:
  ret void
}

define void @eliz.panic(i32 %0, i8* %1, i8* %2) {
entry:
  %3 = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([73 x i8], [73 x i8]* @__panic.base.text, i32 0, i32 0), i8* %2, i8* %1, i32 %0)
  call void @exit(i32 %0)
  ret void
}

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare void @Prints(i8*)

declare void @free(i8*)

declare i8* @memcpy(i8*, i8*, i32)

declare i8* @realloc(i8*, i64)

; Function Attrs: mustprogress noinline optnone
define dso_local i32 @main() #0 {
entry:
  %i = alloca i32, align 4
  %ptr = alloca i32*, align 8
  call void @eliz.init.globals()
  %call.Expr = call i8* @malloc(i32 16)
  %cast.bitcast = bitcast i8* %call.Expr to i32*
  store i32* %cast.bitcast, i32** %ptr, align 8
  %subscript.ptr.load = load i32*, i32** %ptr, align 8
  %subscript.ptr = getelementptr i32, i32* %subscript.ptr.load, i32 0
  store i32 4, i32* %subscript.ptr, align 4
  %subscript.ptr.load1 = load i32*, i32** %ptr, align 8
  %subscript.ptr2 = getelementptr i32, i32* %subscript.ptr.load1, i32 1
  store i32 8, i32* %subscript.ptr2, align 4
  %subscript.ptr.load3 = load i32*, i32** %ptr, align 8
  %subscript.ptr4 = getelementptr i32, i32* %subscript.ptr.load3, i32 2
  store i32 10, i32* %subscript.ptr4, align 4
  %subscript.ptr.load5 = load i32*, i32** %ptr, align 8
  %subscript.ptr6 = getelementptr i32, i32* %subscript.ptr.load5, i32 3
  store i32 34, i32* %subscript.ptr6, align 4
  store i32 0, i32* %i, align 4
  br label %while.cond

while.cond:                                       ; preds = %while.loop, %entry
  %var.load = load i32, i32* %i, align 4
  %cmp.lt = icmp slt i32 %var.load, 4
  br i1 %cmp.lt, label %while.loop, label %while.end

while.loop:                                       ; preds = %while.cond
  %var.load7 = load i32, i32* %i, align 4
  %subscript.ptr.load8 = load i32*, i32** %ptr, align 8
  %subscript.ptr9 = getelementptr i32, i32* %subscript.ptr.load8, i32 %var.load7
  %subscript.load = load i32, i32* %subscript.ptr9, align 4
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str, i32 0, i32 0), i32 %subscript.load)
  %var.load10 = load i32, i32* %i, align 4
  %bin.add = add i32 %var.load10, 1
  store i32 %bin.add, i32* %i, align 4
  br label %while.cond

while.end:                                        ; preds = %while.cond
  %var.load11 = load i32*, i32** %ptr, align 8
  %cast.bitcast12 = bitcast i32* %var.load11 to i8*
  call void @free(i8* %cast.bitcast12)
  ret i32 0
}

attributes #0 = { mustprogress noinline optnone }

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
