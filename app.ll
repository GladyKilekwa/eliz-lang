; This was an Eliz program (powered by LLVM)
; ModuleID = 'app.elz'
source_filename = "app.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%struct.Point = type { i32, i32 }

@const.str = private unnamed_addr constant [11 x i8] c"({d}, {d})\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

define %struct.Point @"Point::new"() {
entry:
  %structlit = alloca %struct.Point, align 8
  %structlit.access.0 = getelementptr %struct.Point, %struct.Point* %structlit, i32 0, i32 0
  store i32 0, i32* %structlit.access.0, align 4
  %structlit.access.1 = getelementptr %struct.Point, %struct.Point* %structlit, i32 0, i32 1
  store i32 0, i32* %structlit.access.1, align 4
  %structlit.load = load %struct.Point, %struct.Point* %structlit, align 4
  ret %struct.Point %structlit.load
}

define %struct.Point @"Point::__add__"(%struct.Point %self, %struct.Point %p) {
entry:
  %structlit = alloca %struct.Point, align 8
  %p2 = alloca %struct.Point, align 8
  %self1 = alloca %struct.Point, align 8
  store %struct.Point %self, %struct.Point* %self1, align 4
  store %struct.Point %p, %struct.Point* %p2, align 4
  %structlit.access.0 = getelementptr %struct.Point, %struct.Point* %structlit, i32 0, i32 0
  %member.ptr = getelementptr %struct.Point, %struct.Point* %self1, i32 0, i32 0
  %member.load = load i32, i32* %member.ptr, align 4
  %member.ptr3 = getelementptr %struct.Point, %struct.Point* %p2, i32 0, i32 0
  %member.load4 = load i32, i32* %member.ptr3, align 4
  %bin.add = add i32 %member.load, %member.load4
  store i32 %bin.add, i32* %structlit.access.0, align 4
  %structlit.access.1 = getelementptr %struct.Point, %struct.Point* %structlit, i32 0, i32 1
  %member.ptr5 = getelementptr %struct.Point, %struct.Point* %self1, i32 0, i32 1
  %member.load6 = load i32, i32* %member.ptr5, align 4
  %member.ptr7 = getelementptr %struct.Point, %struct.Point* %p2, i32 0, i32 1
  %member.load8 = load i32, i32* %member.ptr7, align 4
  %bin.add9 = add i32 %member.load6, %member.load8
  store i32 %bin.add9, i32* %structlit.access.1, align 4
  %structlit.load = load %struct.Point, %struct.Point* %structlit, align 4
  ret %struct.Point %structlit.load
}

define dso_local i32 @main() {
entry:
  %structlit1 = alloca %struct.Point, align 8
  %structlit = alloca %struct.Point, align 8
  %p1 = alloca %struct.Point, align 8
  %structlit.access.0 = getelementptr %struct.Point, %struct.Point* %structlit, i32 0, i32 0
  store i32 90, i32* %structlit.access.0, align 4
  %structlit.access.1 = getelementptr %struct.Point, %struct.Point* %structlit, i32 0, i32 1
  store i32 40, i32* %structlit.access.1, align 4
  %structlit.load = load %struct.Point, %struct.Point* %structlit, align 4
  %structlit.access.02 = getelementptr %struct.Point, %struct.Point* %structlit1, i32 0, i32 0
  store i32 10, i32* %structlit.access.02, align 4
  %structlit.access.13 = getelementptr %struct.Point, %struct.Point* %structlit1, i32 0, i32 1
  store i32 50, i32* %structlit.access.13, align 4
  %structlit.load4 = load %struct.Point, %struct.Point* %structlit1, align 4
  %call.overload = call %struct.Point @"Point::__add__"(%struct.Point %structlit.load, %struct.Point %structlit.load4)
  store %struct.Point %call.overload, %struct.Point* %p1, align 4
  %member.ptr = getelementptr %struct.Point, %struct.Point* %p1, i32 0, i32 0
  %member.load = load i32, i32* %member.ptr, align 4
  %member.ptr5 = getelementptr %struct.Point, %struct.Point* %p1, i32 0, i32 1
  %member.load6 = load i32, i32* %member.ptr5, align 4
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([11 x i8], [11 x i8]* @const.str, i32 0, i32 0), i32 %member.load, i32 %member.load6)
  ret i32 0
}

!llvm.module.flags = !{!0, !1, !2}

!0 = !{i32 7, !"PIC Level", i32 2}
!1 = !{i32 7, !"PIE Level", i32 2}
!2 = !{i32 7, !"frame-pointer", i32 2}
