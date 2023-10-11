; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:w-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-w64-windows-gnu"

@const.str = private unnamed_addr constant [21 x i8] c"Hello, from Windows!\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

; Function Attrs: mustprogress noinline optnone
define dso_local i32 @main() #0 {
entry:
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([21 x i8], [21 x i8]* @const.str, i32 0, i32 0))
  ret i32 0
}

attributes #0 = { mustprogress noinline optnone }

!llvm.module.flags = !{!0, !1, !2}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 8, !"PIC Level", i32 2}
!2 = !{i32 7, !"uwtable", i32 2}
