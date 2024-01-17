; This was an Eliz program (powered by LLVM)
; Generated on 17/1/2024 at 22:5:8
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@global_argc = global i32 0, align 4
@global_argv = global i8** null, align 4
@const.str = private unnamed_addr constant [10 x i8] c"[%d]: %s\0A\00", align 1
@const.str.1 = private unnamed_addr constant [2 x i8] c"\0A\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

define void @eliz.init.globals() {
entry:
  %call.expr = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([2 x i8], [2 x i8]* @const.str.1, i32 0, i32 0))
  store i32 %call.expr, i32* @global_argc, align 4
  ret void
}

define void @foo() {
entry:
  %var.load = load i32, i32* @global_argc, align 4
  %subscript.ptr.load = load i8**, i8*** @global_argv, align 8
  %subscript.ptr = getelementptr i8*, i8** %subscript.ptr.load, i32 0
  %subscript.load = load i8*, i8** %subscript.ptr, align 8
  %call.expr = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([10 x i8], [10 x i8]* @const.str, i32 0, i32 0), i32 %var.load, i8* %subscript.load)
  ret void
}

; Function Attrs: mustprogress noinline optnone
define dso_local void @main(i32 %argc, i8** %argv) #0 {
entry:
  %argv2 = alloca i8**, align 8
  %argc1 = alloca i32, align 4
  call void @eliz.init.globals()
  store i32 %argc, i32* %argc1, align 4
  store i8** %argv, i8*** %argv2, align 8
  %var.load = load i32, i32* %argc1, align 4
  store i32 %var.load, i32* @global_argc, align 4
  %var.load3 = load i8**, i8*** %argv2, align 8
  store i8** %var.load3, i8*** @global_argv, align 8
  call void @foo()
  ret void
}

attributes #0 = { mustprogress noinline optnone }

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
