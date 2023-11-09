; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%"struct.List<i32>" = type { i64, i32* }

@const.str = private unnamed_addr constant [5 x i8] c"true\00", align 1
@const.str.1 = private unnamed_addr constant [6 x i8] c"false\00", align 1
@const.str.2 = private unnamed_addr constant [10 x i8] c"Size: {d}\00", align 1
@const.str.3 = private unnamed_addr constant [10 x i8] c"Size: {d}\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

define i8* @"bool::toString"(i1 %self) {
entry:
  %self1 = alloca i1, align 1
  store i1 %self, i1* %self1, align 1
  %var.load = load i1, i1* %self1, align 1
  br i1 %var.load, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  ret i8* getelementptr inbounds ([5 x i8], [5 x i8]* @const.str, i32 0, i32 0)
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  ret i8* getelementptr inbounds ([6 x i8], [6 x i8]* @const.str.1, i32 0, i32 0)
}

declare void @"ZnSomeMangledC++Name"()

define i32 @main() {
entry:
  %l = alloca %"struct.List<i32>", align 8
  %call.expr = call %"struct.List<i32>" @"List<i32>"()
  store %"struct.List<i32>" %call.expr, %"struct.List<i32>"* %l, align 8
  %member.ptr = getelementptr %"struct.List<i32>", %"struct.List<i32>"* %l, i32 0, i32 0
  store i64 100, i64* %member.ptr, align 8
  %member.ptr1 = getelementptr %"struct.List<i32>", %"struct.List<i32>"* %l, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr1, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([10 x i8], [10 x i8]* @const.str.2, i32 0, i32 0), i64 %member.load)
  %var.load = load %"struct.List<i32>", %"struct.List<i32>"* %l, align 8
  %var.load2 = load %"struct.List<i32>", %"struct.List<i32>"* %l, align 8
  call void @"List<T>::clear<i32>"(%"struct.List<i32>" %var.load2)
  %member.ptr3 = getelementptr %"struct.List<i32>", %"struct.List<i32>"* %l, i32 0, i32 0
  %member.load4 = load i64, i64* %member.ptr3, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([10 x i8], [10 x i8]* @const.str.3, i32 0, i32 0), i64 %member.load4)
  ret i32 0
}

define %"struct.List<i32>" @"List<i32>"() {
entry:
  %structlit = alloca %"struct.List<i32>", align 8
  %structlit.access.1 = getelementptr %"struct.List<i32>", %"struct.List<i32>"* %structlit, i32 0, i32 1
  %call.expr = call i8* @malloc(i32 4096)
  %cast.bitcast = bitcast i8* %call.expr to i32*
  store i32* %cast.bitcast, i32** %structlit.access.1, align 8
  %structlit.access.0 = getelementptr %"struct.List<i32>", %"struct.List<i32>"* %structlit, i32 0, i32 0
  store i64 0, i64* %structlit.access.0, align 8
  %structlit.load = load %"struct.List<i32>", %"struct.List<i32>"* %structlit, align 8
  ret %"struct.List<i32>" %structlit.load
}

declare void @"List<T>::clear<i32>"(%"struct.List<i32>"*, i32)

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
