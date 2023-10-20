; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%"struct.Point<i64>.0" = type { i64, i64 }
%"struct.Point<i32>" = type { i32, i32 }
%"struct.Point<i64>" = type { i64, i64 }
%"struct.Point<i64>.1" = type { i64, i64 }
%"struct.Point<i32>.2" = type { i32, i32 }

@const.str = private unnamed_addr constant [11 x i8] c"({d}, {d})\00", align 1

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
  %p = alloca %"struct.Point<i64>.0", align 8
  %0 = call %"struct.Point<i32>" @"Point::new<i32>"(i32 0, i32 0)
  %1 = call %"struct.Point<i64>.0" @"changeX<i64>"(%"struct.Point<i32>" %0, i64 50)
  store %"struct.Point<i64>.0" %1, %"struct.Point<i64>.0"* %p, align 8
  %member.ptr = getelementptr %"struct.Point<i64>.0", %"struct.Point<i64>.0"* %p, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  %member.ptr1 = getelementptr %"struct.Point<i64>.0", %"struct.Point<i64>.0"* %p, i32 0, i32 1
  %member.load2 = load i64, i64* %member.ptr1, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([11 x i8], [11 x i8]* @const.str, i32 0, i32 0), i64 %member.load, i64 %member.load2)
  ret i32 0
}

define %"struct.Point<i64>.0" @"changeX<i64>"(%"struct.Point<i64>" %this, i64 %x) {
entry:
  %structlit = alloca %"struct.Point<i64>.1", align 8
  %x2 = alloca i64, align 8
  %this1 = alloca %"struct.Point<i64>", align 8
  store %"struct.Point<i64>" %this, %"struct.Point<i64>"* %this1, align 8
  store i64 %x, i64* %x2, align 8
  %structlit.access.0 = getelementptr %"struct.Point<i64>.1", %"struct.Point<i64>.1"* %structlit, i32 0, i32 0
  %var.load = load i64, i64* %x2, align 8
  store i64 %var.load, i64* %structlit.access.0, align 8
  %structlit.access.1 = getelementptr %"struct.Point<i64>.1", %"struct.Point<i64>.1"* %structlit, i32 0, i32 1
  %member.ptr = getelementptr %"struct.Point<i64>", %"struct.Point<i64>"* %this1, i32 0, i32 1
  %member.load = load i64, i64* %member.ptr, align 8
  store i64 %member.load, i64* %structlit.access.1, align 8
  %structlit.load = load %"struct.Point<i64>.1", %"struct.Point<i64>.1"* %structlit, align 8
  ret %"struct.Point<i64>.1" %structlit.load
}

define %"struct.Point<i32>" @"Point::new<i32>"(i32 %x, i32 %y) {
entry:
  %structlit = alloca %"struct.Point<i32>.2", align 8
  %y2 = alloca i32, align 4
  %x1 = alloca i32, align 4
  store i32 %x, i32* %x1, align 4
  store i32 %y, i32* %y2, align 4
  %structlit.access.0 = getelementptr %"struct.Point<i32>.2", %"struct.Point<i32>.2"* %structlit, i32 0, i32 0
  %var.load = load i32, i32* %x1, align 4
  store i32 %var.load, i32* %structlit.access.0, align 4
  %structlit.access.1 = getelementptr %"struct.Point<i32>.2", %"struct.Point<i32>.2"* %structlit, i32 0, i32 1
  %var.load3 = load i32, i32* %y2, align 4
  store i32 %var.load3, i32* %structlit.access.1, align 4
  %structlit.load = load %"struct.Point<i32>.2", %"struct.Point<i32>.2"* %structlit, align 4
  ret %"struct.Point<i32>.2" %structlit.load
}

attributes #0 = { mustprogress noinline optnone }

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
