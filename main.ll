; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%"struct.Vector<double>" = type { i64, double* }
%"struct.Vector<i32>" = type { i64, i32* }

@zerodivcheck.msg = private unnamed_addr constant [111 x i8] c"[ELIZ] PANIC! The program panicked at main.elz:15:4\0A  NullPointerError: Attempt to dereference a null pointer\0A\00", align 1
@const.str = private unnamed_addr constant [11 x i8] c"Value: %d\0A\00", align 1
@zerodivcheck.msg.1 = private unnamed_addr constant [112 x i8] c"[ELIZ] PANIC! The program panicked at main.elz:19:11\0A  NullPointerError: Attempt to dereference a null pointer\0A\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

define i32 @main() {
entry:
  %v3 = alloca %"struct.Vector<double>", align 8
  %v2 = alloca %"struct.Vector<double>", align 8
  %v = alloca %"struct.Vector<i32>", align 8
  %0 = call %"struct.Vector<i32>" @"Vector::new<i32>"()
  store %"struct.Vector<i32>" %0, %"struct.Vector<i32>"* %v, align 8
  %var.load = load %"struct.Vector<i32>", %"struct.Vector<i32>"* %v, align 8
  %var.load1 = load %"struct.Vector<i32>", %"struct.Vector<i32>"* %v, align 8
  call void @"Vector::push<i32>"(%"struct.Vector<i32>" %var.load1, i32 90)
  %var.load2 = load %"struct.Vector<i32>", %"struct.Vector<i32>"* %v, align 8
  %var.load3 = load %"struct.Vector<i32>", %"struct.Vector<i32>"* %v, align 8
  %1 = call i32 @"Vector::get<i32>"(%"struct.Vector<i32>" %var.load3)
  %2 = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([11 x i8], [11 x i8]* @const.str, i32 0, i32 0), i32 %1)
  %3 = call %"struct.Vector<double>" @"Vector::new<double>"()
  store %"struct.Vector<double>" %3, %"struct.Vector<double>"* %v2, align 8
  ret i32 0
}

define %"struct.Vector<i32>" @"Vector::new<i32>"() {
entry:
  %structlit = alloca %"struct.Vector<i32>", align 8
  %structlit.access.1 = getelementptr %"struct.Vector<i32>", %"struct.Vector<i32>"* %structlit, i32 0, i32 1
  %0 = call i8* @malloc(i32 4)
  %cast.bitcast = bitcast i8* %0 to i32*
  store i32* %cast.bitcast, i32** %structlit.access.1, align 8
  %structlit.access.0 = getelementptr %"struct.Vector<i32>", %"struct.Vector<i32>"* %structlit, i32 0, i32 0
  store i64 0, i64* %structlit.access.0, align 8
  %structlit.load = load %"struct.Vector<i32>", %"struct.Vector<i32>"* %structlit, align 8
  ret %"struct.Vector<i32>" %structlit.load
}

define void @"Vector::push<i32>"(%"struct.Vector<i32>" %this, i32 %val) {
entry:
  %val2 = alloca i32, align 4
  %this1 = alloca %"struct.Vector<i32>", align 8
  store %"struct.Vector<i32>" %this, %"struct.Vector<i32>"* %this1, align 8
  store i32 %val, i32* %val2, align 4
  %member.ptr = getelementptr %"struct.Vector<i32>", %"struct.Vector<i32>"* %this1, i32 0, i32 1
  %member.load = load i32*, i32** %member.ptr, align 8
  %derefnullcheck.cond = icmp eq i32* %member.load, null
  br i1 %derefnullcheck.cond, label %derefnullcheck.segfault, label %derefnullcheck.ok

derefnullcheck.segfault:                          ; preds = %entry
  %0 = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([111 x i8], [111 x i8]* @zerodivcheck.msg, i32 0, i32 0))
  call void @exit(i32 1)
  br label %derefnullcheck.ok

derefnullcheck.ok:                                ; preds = %derefnullcheck.segfault, %entry
  %deref = load i32, i32* %member.load, align 4
  %var.load = load i32, i32* %val2, align 4
  store i32 %var.load, i32* %member.load, align 4
  ret void
}

define i32 @"Vector::get<i32>"(%"struct.Vector<i32>" %this) {
entry:
  %this1 = alloca %"struct.Vector<i32>", align 8
  store %"struct.Vector<i32>" %this, %"struct.Vector<i32>"* %this1, align 8
  %member.ptr = getelementptr %"struct.Vector<i32>", %"struct.Vector<i32>"* %this1, i32 0, i32 1
  %member.load = load i32*, i32** %member.ptr, align 8
  %derefnullcheck.cond = icmp eq i32* %member.load, null
  br i1 %derefnullcheck.cond, label %derefnullcheck.segfault, label %derefnullcheck.ok

derefnullcheck.segfault:                          ; preds = %entry
  %0 = call i32 (i8*, ...) @printf(i8* getelementptr inbounds ([112 x i8], [112 x i8]* @zerodivcheck.msg.1, i32 0, i32 0))
  call void @exit(i32 1)
  br label %derefnullcheck.ok

derefnullcheck.ok:                                ; preds = %derefnullcheck.segfault, %entry
  %deref = load i32, i32* %member.load, align 4
  ret i32 %deref
}

define %"struct.Vector<double>" @"Vector::new<double>"() {
entry:
  %structlit = alloca %"struct.Vector<double>", align 8
  %structlit.access.1 = getelementptr %"struct.Vector<double>", %"struct.Vector<double>"* %structlit, i32 0, i32 1
  %0 = call i8* @malloc(i32 8)
  %cast.bitcast = bitcast i8* %0 to double*
  store double* %cast.bitcast, double** %structlit.access.1, align 8
  %structlit.access.0 = getelementptr %"struct.Vector<double>", %"struct.Vector<double>"* %structlit, i32 0, i32 0
  store i64 0, i64* %structlit.access.0, align 8
  %structlit.load = load %"struct.Vector<double>", %"struct.Vector<double>"* %structlit, align 8
  ret %"struct.Vector<double>" %structlit.load
}

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
