; This was an Eliz program (powered by LLVM)
; Generated on 17/1/2024 at 19:46:33
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@PI = global i8* null, align 4
@const.str = private unnamed_addr constant [4 x i8] c"%s\0A\00", align 1
@const.str.1 = private unnamed_addr constant [7 x i8] c"Hello!\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

define void @eliz.init.globals() {
entry:
  store i8* getelementptr inbounds ([7 x i8], [7 x i8]* @const.str.1, i32 0, i32 0), i8** @PI, align 8
  ret void
}

; Function Attrs: mustprogress noinline optnone
define dso_local i32 @main() #0 {
entry:
  call void @eliz.init.globals()
  %var.load = load i8*, i8** @PI, align 8
  %call.expr = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([4 x i8], [4 x i8]* @const.str, i32 0, i32 0), i8* %var.load)
  ret i32 0
}

attributes #0 = { mustprogress noinline optnone }

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
