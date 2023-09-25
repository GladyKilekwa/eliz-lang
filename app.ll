; This was an Eliz program (powered by LLVM)
; ModuleID = 'app.elz'
source_filename = "app.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@zerodivcheck.msg = private unnamed_addr constant [61 x i8] c"[ELIZ] (DivisionByZeroError): Division by zero not possible.\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

define dso_local i32 @main() {
entry:
  br i1 true, label %zerodivcheck.zeroexception, label %zerodivcheck.ok

zerodivcheck.zeroexception:                       ; preds = %entry
  %0 = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([61 x i8], [61 x i8]* @zerodivcheck.msg, i32 0, i32 0))
  call void @exit(i32 1)
  br label %zerodivcheck.ok

zerodivcheck.ok:                                  ; preds = %zerodivcheck.zeroexception, %entry
  ret i32 0
}

!llvm.module.flags = !{!0, !1, !2}

!0 = !{i32 7, !"PIC Level", i32 2}
!1 = !{i32 7, !"PIE Level", i32 2}
!2 = !{i32 7, !"frame-pointer", i32 2}
