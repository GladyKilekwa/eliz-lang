; This was an Eliz program (powered by LLVM)
; ModuleID = 'app.elz'
source_filename = "app.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%struct.Result = type { i8, i8*, i8* }

@const.str = private unnamed_addr constant [13 x i8] c"Exit Success\00", align 1
@const.str.1 = private unnamed_addr constant [5 x i8] c"Main\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

define %struct.Result @"Result::get"(i8 %code, i8* %message, i8* %source) {
entry:
  %res = alloca %struct.Result, align 8
  %source3 = alloca i8*, align 8
  %message2 = alloca i8*, align 8
  %code1 = alloca i8, align 1
  store i8 %code, i8* %code1, align 1
  store i8* %message, i8** %message2, align 8
  store i8* %source, i8** %source3, align 8
  %initlist.member.ptr = getelementptr %struct.Result, %struct.Result* %res, i32 0, i32 0
  %var.load = load i8, i8* %code1, align 1
  store i8 %var.load, i8* %initlist.member.ptr, align 1
  %initlist.member.ptr4 = getelementptr %struct.Result, %struct.Result* %res, i32 0, i32 1
  %var.load5 = load i8*, i8** %message2, align 8
  store i8* %var.load5, i8** %initlist.member.ptr4, align 8
  %initlist.member.ptr6 = getelementptr %struct.Result, %struct.Result* %res, i32 0, i32 2
  %var.load7 = load i8*, i8** %source3, align 8
  store i8* %var.load7, i8** %initlist.member.ptr6, align 8
  %var.load8 = load %struct.Result, %struct.Result* %res, align 8
  ret %struct.Result %var.load8
}

define %struct.Result @Main() {
entry:
  %0 = call %struct.Result @"Result::get"(i8 0, i8* getelementptr inbounds ([13 x i8], [13 x i8]* @const.str, i32 0, i32 0), i8* getelementptr inbounds ([5 x i8], [5 x i8]* @const.str.1, i32 0, i32 0))
  ret %struct.Result %0
}

define dso_local i32 @main(i32 %argc, i8** %argv) {
entry:
  %res = alloca %struct.Result, align 8
  %argv2 = alloca i8**, align 8
  %argc1 = alloca i32, align 4
  store i32 %argc, i32* %argc1, align 4
  store i8** %argv, i8*** %argv2, align 8
  %0 = call %struct.Result @Main()
  store %struct.Result %0, %struct.Result* %res, align 8
  %member.ptr = getelementptr %struct.Result, %struct.Result* %res, i32 0, i32 0
  %member.load = load i8, i8* %member.ptr, align 1
  %cast.int = sext i8 %member.load to i32
  ret i32 %cast.int
}

!llvm.module.flags = !{!0, !1, !2}

!0 = !{i32 7, !"PIC Level", i32 2}
!1 = !{i32 7, !"PIE Level", i32 2}
!2 = !{i32 7, !"frame-pointer", i32 2}
