; This was an Eliz program (powered by LLVM)
; ModuleID = 'app.elz'
source_filename = "app.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%struct.Number = type { i64, i8* }

@const.str = private unnamed_addr constant [5 x i8] c"true\00", align 1
@const.str.1 = private unnamed_addr constant [6 x i8] c"false\00", align 1
@const.str.2 = private unnamed_addr constant [10 x i8] c"{d} + {d}\00", align 1
@const.str.3 = private unnamed_addr constant [9 x i8] c"Number: \00", align 1
@const.str.4 = private unnamed_addr constant [13 x i8] c"  Value: {d}\00", align 1
@const.str.5 = private unnamed_addr constant [13 x i8] c"  Label: {s}\00", align 1
@const.str.6 = private unnamed_addr constant [5 x i8] c"f(x)\00", align 1
@const.str.7 = private unnamed_addr constant [3 x i8] c"n1\00", align 1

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

define i64 @"Number::__add__"(%struct.Number %self, i32 %v) {
entry:
  %v2 = alloca i32, align 4
  %self1 = alloca %struct.Number, align 8
  store %struct.Number %self, %struct.Number* %self1, align 8
  store i32 %v, i32* %v2, align 4
  %member.ptr = getelementptr %struct.Number, %struct.Number* %self1, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  %var.load = load i32, i32* %v2, align 4
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([10 x i8], [10 x i8]* @const.str.2, i32 0, i32 0), i64 %member.load, i32 %var.load)
  %member.ptr3 = getelementptr %struct.Number, %struct.Number* %self1, i32 0, i32 0
  %member.load4 = load i64, i64* %member.ptr3, align 8
  %var.load5 = load i32, i32* %v2, align 4
  %cast.int = sext i32 %var.load5 to i64
  %bin.add = add i64 %member.load4, %cast.int
  ret i64 %bin.add
}

define i1 @"Number::__eq__"(%struct.Number %self, %struct.Number %rhs) {
entry:
  %rhs2 = alloca %struct.Number, align 8
  %self1 = alloca %struct.Number, align 8
  store %struct.Number %self, %struct.Number* %self1, align 8
  store %struct.Number %rhs, %struct.Number* %rhs2, align 8
  %member.ptr = getelementptr %struct.Number, %struct.Number* %self1, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  %member.ptr3 = getelementptr %struct.Number, %struct.Number* %rhs2, i32 0, i32 0
  %member.load4 = load i64, i64* %member.ptr3, align 8
  %cmp.eq = icmp eq i64 %member.load, %member.load4
  ret i1 %cmp.eq
}

define i1 @"Number::__ne__"(%struct.Number %self, %struct.Number %rhs) {
entry:
  %rhs2 = alloca %struct.Number, align 8
  %self1 = alloca %struct.Number, align 8
  store %struct.Number %self, %struct.Number* %self1, align 8
  store %struct.Number %rhs, %struct.Number* %rhs2, align 8
  %member.ptr = getelementptr %struct.Number, %struct.Number* %self1, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  %member.ptr3 = getelementptr %struct.Number, %struct.Number* %rhs2, i32 0, i32 0
  %member.load4 = load i64, i64* %member.ptr3, align 8
  %cmp.ne = icmp ne i64 %member.load, %member.load4
  ret i1 %cmp.ne
}

define i32 @"Number::print"(%struct.Number* byref %self) {
entry:
  %self1 = alloca %struct.Number*, align 8
  store %struct.Number* %self, %struct.Number** %self1, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([9 x i8], [9 x i8]* @const.str.3, i32 0, i32 0))
  %deref = load %struct.Number*, %struct.Number** %self1, align 8
  %member.ptr = getelementptr %struct.Number, %struct.Number* %deref, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([13 x i8], [13 x i8]* @const.str.4, i32 0, i32 0), i64 %member.load)
  %deref2 = load %struct.Number*, %struct.Number** %self1, align 8
  %member.ptr3 = getelementptr %struct.Number, %struct.Number* %deref2, i32 0, i32 1
  %member.load4 = load i8*, i8** %member.ptr3, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([13 x i8], [13 x i8]* @const.str.5, i32 0, i32 0), i8* %member.load4)
  ret i32 0
}

define i32 @f(i32 %x) {
entry:
  %x1 = alloca i32, align 4
  store i32 %x, i32* %x1, align 4
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([5 x i8], [5 x i8]* @const.str.6, i32 0, i32 0))
  ret i32 0
}

define dso_local i32 @main() {
entry:
  %x = alloca %struct.Number, align 8
  %initlist.member.ptr = getelementptr %struct.Number, %struct.Number* %x, i32 0, i32 0
  store i64 45, i64* %initlist.member.ptr, align 8
  %initlist.member.ptr1 = getelementptr %struct.Number, %struct.Number* %x, i32 0, i32 1
  store i8* getelementptr inbounds ([3 x i8], [3 x i8]* @const.str.7, i32 0, i32 0), i8** %initlist.member.ptr1, align 8
  %0 = call i32 @f(i32 56)
  ret i32 0
}

!llvm.module.flags = !{!0, !1, !2}

!0 = !{i32 7, !"PIC Level", i32 2}
!1 = !{i32 7, !"PIE Level", i32 2}
!2 = !{i32 7, !"frame-pointer", i32 2}
