; This was an Eliz program (powered by LLVM)
; Generated on 27/12/2026 at 21:22:7
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:o-i64:64-i128:128-n32:64-S128"
target triple = "arm64-apple-darwin25.5.0"

@__panic.base.text = private unnamed_addr constant [73 x i8] c"[ELIZ] PANIC! The program panicked at %s:\0A  %s\0A-- Exiting with code: %d\0A\00", align 1
@const.str = private unnamed_addr constant [7 x i8] c"Hello!\00", align 1
@const.str.1 = private unnamed_addr constant [3 x i8] c"%s\00", align 1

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

; Function Attrs: mustprogress noinline optnone
define dso_local i32 @main(i32 %a) #0 {
entry:
  %s = alloca i8*, align 8
  %a1 = alloca i32, align 4
  call void @eliz.init.globals()
  store i32 %a, i32* %a1, align 4
  store i8* getelementptr inbounds ([7 x i8], [7 x i8]* @const.str, i32 0, i32 0), i8** %s, align 8
  %var.load = load i8*, i8** %s, align 8
  %call.expr = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([3 x i8], [3 x i8]* @const.str.1, i32 0, i32 0), i8* %var.load)
  ret i32 0
}

attributes #0 = { mustprogress noinline optnone }

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
