; This was an Eliz program (powered by LLVM)
; ModuleID = 'app.elz'
source_filename = "app.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%struct.Point = type { i64, i64 }

@const.str = private unnamed_addr constant [25 x i8] c"Point { x: {d}, y: {d} }\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

define void @"Point::print"(%struct.Point %self) {
entry:
  %self1 = alloca %struct.Point, align 8
  store %struct.Point %self, %struct.Point* %self1, align 8
  %member.ptr = getelementptr %struct.Point, %struct.Point* %self1, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  %member.ptr2 = getelementptr %struct.Point, %struct.Point* %self1, i32 0, i32 1
  %member.load3 = load i64, i64* %member.ptr2, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([25 x i8], [25 x i8]* @const.str, i32 0, i32 0), i64 %member.load, i64 %member.load3)
  ret void
}

define %struct.Point @"Point::get"(i64 %x, i64 %y) {
entry:
  %structlit = alloca %struct.Point, align 8
  %y2 = alloca i64, align 8
  %x1 = alloca i64, align 8
  store i64 %x, i64* %x1, align 8
  store i64 %y, i64* %y2, align 8
  %structlit.access.1 = getelementptr %struct.Point, %struct.Point* %structlit, i32 0, i32 1
  %var.load = load i64, i64* %y2, align 8
  store i64 %var.load, i64* %structlit.access.1, align 8
  %structlit.access.0 = getelementptr %struct.Point, %struct.Point* %structlit, i32 0, i32 0
  %var.load3 = load i64, i64* %x1, align 8
  store i64 %var.load3, i64* %structlit.access.0, align 8
  %structlit.load = load %struct.Point, %struct.Point* %structlit, align 8
  ret %struct.Point %structlit.load
}

define dso_local i32 @main() {
entry:
  %0 = call %struct.Point @"Point::get"(i64 45, i64 150)
  call void @"Point::print"(%struct.Point %0)
  ret i32 0
}

!llvm.module.flags = !{!0, !1, !2}

!0 = !{i32 7, !"PIC Level", i32 2}
!1 = !{i32 7, !"PIE Level", i32 2}
!2 = !{i32 7, !"frame-pointer", i32 2}
