; This was an Eliz program (powered by LLVM)
; ModuleID = 'main.elz'
source_filename = "main.elz"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%struct.String = type { i64, i64, i8* }

@const.str = private unnamed_addr constant [54 x i8] c"[ESL:String] Failed to allocate memory for the String\00", align 1
@const.str.4 = private unnamed_addr constant [54 x i8] c"[ESL:String] Failed to allocate memory for the String\00", align 1
@const.str.5 = private unnamed_addr constant [56 x i8] c"[ESL:String] Failed to reallocate memory for the String\00", align 1
@const.str.6 = private unnamed_addr constant [56 x i8] c"[ESL:String] Failed to reallocate memory for the String\00", align 1
@const.str.7 = private unnamed_addr constant [13 x i8] c"Binary:  {d}\00", align 1
@const.str.8 = private unnamed_addr constant [13 x i8] c"Decimal: {d}\00", align 1
@const.str.9 = private unnamed_addr constant [13 x i8] c"Hexa:    {d}\00", align 1
@const.str.10 = private unnamed_addr constant [13 x i8] c"Normal:  {d}\00", align 1

declare i32 @printf(i8*, ...)

declare i32 @scanf(i8*, ...)

declare void @exit(i32)

declare i8* @malloc(i32)

declare void @Println(i8*, ...)

declare void @Printf(i8*, ...)

declare i32 @Prints(i8*)

declare void @Println.1(i8*, ...)

declare void @Printf.2(i8*, ...)

declare i32 @Prints.3(i8*)

declare void @free(i8*)

declare i8* @memcpy(i8*, i8*, i32)

declare i8* @realloc(i8*, i64)

define i64 @"str::size"(i8* %self) {
entry:
  %c = alloca i8, align 1
  %i = alloca i64, align 8
  %self1 = alloca i8*, align 8
  store i8* %self, i8** %self1, align 8
  store i64 0, i64* %i, align 8
  %subscript.ptr.load = load i8*, i8** %self1, align 8
  %subscript.ptr = getelementptr i8, i8* %subscript.ptr.load, i32 0
  %subscript.load = load i8, i8* %subscript.ptr, align 1
  store i8 %subscript.load, i8* %c, align 1
  br label %while.cond

while.cond:                                       ; preds = %while.loop, %entry
  %var.load = load i8, i8* %c, align 1
  %cmp.ne = icmp ne i8 %var.load, 0
  br i1 %cmp.ne, label %while.loop, label %while.end

while.loop:                                       ; preds = %while.cond
  %subscript.ptr.load2 = load i8*, i8** %self1, align 8
  %var.load3 = load i64, i64* %i, align 8
  %subscript.ptr4 = getelementptr i8, i8* %subscript.ptr.load2, i64 %var.load3
  %subscript.load5 = load i8, i8* %subscript.ptr4, align 1
  store i8 %subscript.load5, i8* %c, align 1
  %var.load6 = load i64, i64* %i, align 8
  %bin.add = add i64 %var.load6, 1
  store i64 %bin.add, i64* %i, align 8
  br label %while.cond

while.end:                                        ; preds = %while.cond
  %var.load7 = load i64, i64* %i, align 8
  %cmp.gt = icmp sgt i64 %var.load7, 0
  br i1 %cmp.gt, label %if.then, label %if.else

if.then:                                          ; preds = %while.end
  %var.load8 = load i64, i64* %i, align 8
  %bin.sub = sub i64 %var.load8, 1
  ret i64 %bin.sub
  br label %if.end

if.else:                                          ; preds = %while.end
  ret i64 0
  br label %if.end

if.end:                                           ; preds = %if.else, %if.then
  ret i64 0
}

define i64 @"str::c_size"(i8* %self) {
entry:
  %self1 = alloca i8*, align 8
  store i8* %self, i8** %self1, align 8
  %var.load = load i8*, i8** %self1, align 8
  %var.load2 = load i8*, i8** %self1, align 8
  %call.expr = call i64 @"str::size"(i8* %var.load2)
  %bin.add = add i64 %call.expr, 1
  ret i64 %bin.add
}

define %struct.String @"String::new"() {
entry:
  %structlit = alloca %struct.String, align 8
  %allocated = alloca i8*, align 8
  %call.expr = call i8* @malloc(i32 1024)
  store i8* %call.expr, i8** %allocated, align 8
  %var.load = load i8*, i8** %allocated, align 8
  %cmp.eq = icmp eq i8* %var.load, null
  br i1 %cmp.eq, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([54 x i8], [54 x i8]* @const.str, i32 0, i32 0))
  call void @exit(i32 1)
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  %structlit.access.1 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 1
  store i64 1024, i64* %structlit.access.1, align 8
  %structlit.access.2 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 2
  %var.load1 = load i8*, i8** %allocated, align 8
  store i8* %var.load1, i8** %structlit.access.2, align 8
  %structlit.access.0 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 0
  store i64 0, i64* %structlit.access.0, align 8
  %structlit.load = load %struct.String, %struct.String* %structlit, align 8
  ret %struct.String %structlit.load
}

define %struct.String @"String::get"(i8* %str) {
entry:
  %s = alloca %struct.String, align 8
  %structlit = alloca %struct.String, align 8
  %alloc_mem = alloca i8*, align 8
  %mem_to_alloc = alloca i64, align 8
  %str_size = alloca i64, align 8
  %str1 = alloca i8*, align 8
  store i8* %str, i8** %str1, align 8
  %var.load = load i8*, i8** %str1, align 8
  %var.load2 = load i8*, i8** %str1, align 8
  %call.expr = call i64 @"str::c_size"(i8* %var.load2)
  store i64 %call.expr, i64* %str_size, align 8
  %var.load3 = load i64, i64* %str_size, align 8
  %bin.mul = mul i64 %var.load3, 2
  store i64 %bin.mul, i64* %mem_to_alloc, align 8
  %var.load4 = load i64, i64* %mem_to_alloc, align 8
  %cast.int = trunc i64 %var.load4 to i32
  %call.expr5 = call i8* @malloc(i32 %cast.int)
  store i8* %call.expr5, i8** %alloc_mem, align 8
  %var.load6 = load i8*, i8** %alloc_mem, align 8
  %cmp.eq = icmp eq i8* %var.load6, null
  br i1 %cmp.eq, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([54 x i8], [54 x i8]* @const.str.4, i32 0, i32 0))
  call void @exit(i32 1)
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  %var.load7 = load i8*, i8** %alloc_mem, align 8
  %var.load8 = load i8*, i8** %str1, align 8
  %var.load9 = load i8*, i8** %str1, align 8
  %var.load10 = load i8*, i8** %str1, align 8
  %call.expr11 = call i64 @"str::size"(i8* %var.load10)
  %cast.int12 = trunc i64 %call.expr11 to i32
  %call.expr13 = call i8* @memcpy(i8* %var.load7, i8* %var.load8, i32 %cast.int12)
  %structlit.access.1 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 1
  %var.load14 = load i64, i64* %mem_to_alloc, align 8
  store i64 %var.load14, i64* %structlit.access.1, align 8
  %structlit.access.2 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 2
  %var.load15 = load i8*, i8** %alloc_mem, align 8
  store i8* %var.load15, i8** %structlit.access.2, align 8
  %structlit.access.0 = getelementptr %struct.String, %struct.String* %structlit, i32 0, i32 0
  %var.load16 = load i8*, i8** %str1, align 8
  %var.load17 = load i8*, i8** %str1, align 8
  %call.expr18 = call i64 @"str::size"(i8* %var.load17)
  store i64 %call.expr18, i64* %structlit.access.0, align 8
  %structlit.load = load %struct.String, %struct.String* %structlit, align 8
  store %struct.String %structlit.load, %struct.String* %s, align 8
  %var.load19 = load %struct.String, %struct.String* %s, align 8
  ret %struct.String %var.load19
}

define i8* @"String::data"(%struct.String %self) {
entry:
  %s = alloca i8*, align 8
  %self1 = alloca %struct.String, align 8
  store %struct.String %self, %struct.String* %self1, align 8
  %member.ptr = getelementptr %struct.String, %struct.String* %self1, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  %bin.add = add i64 %member.load, 1
  %cast.int = trunc i64 %bin.add to i32
  %call.expr = call i8* @malloc(i32 %cast.int)
  store i8* %call.expr, i8** %s, align 8
  %var.load = load i8*, i8** %s, align 8
  %member.ptr2 = getelementptr %struct.String, %struct.String* %self1, i32 0, i32 2
  %member.load3 = load i8*, i8** %member.ptr2, align 8
  %member.ptr4 = getelementptr %struct.String, %struct.String* %self1, i32 0, i32 0
  %member.load5 = load i64, i64* %member.ptr4, align 8
  %cast.int6 = trunc i64 %member.load5 to i32
  %call.expr7 = call i8* @memcpy(i8* %var.load, i8* %member.load3, i32 %cast.int6)
  %subscript.ptr.load = load i8*, i8** %s, align 8
  %member.ptr8 = getelementptr %struct.String, %struct.String* %self1, i32 0, i32 0
  %member.load9 = load i64, i64* %member.ptr8, align 8
  %bin.add10 = add i64 %member.load9, 1
  %subscript.ptr = getelementptr i8, i8* %subscript.ptr.load, i64 %bin.add10
  store i8 0, i8* %subscript.ptr, align 1
  %var.load11 = load i8*, i8** %s, align 8
  ret i8* %var.load11
}

define i64 @"String::size"(%struct.String %self) {
entry:
  %self1 = alloca %struct.String, align 8
  store %struct.String %self, %struct.String* %self1, align 8
  %member.ptr = getelementptr %struct.String, %struct.String* %self1, i32 0, i32 0
  %member.load = load i64, i64* %member.ptr, align 8
  ret i64 %member.load
}

define void @"String::assign"(%struct.String* byref %self, i8* %str) {
entry:
  %str2 = alloca i8*, align 8
  %self1 = alloca %struct.String*, align 8
  store %struct.String* %self, %struct.String** %self1, align 8
  store i8* %str, i8** %str2, align 8
  %var.load = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr = getelementptr %struct.String, %struct.String* %var.load, i32 0, i32 1
  %member.load = load i64, i64* %member.ptr, align 8
  %var.load3 = load i8*, i8** %str2, align 8
  %var.load4 = load i8*, i8** %str2, align 8
  %call.expr = call i64 @"str::c_size"(i8* %var.load4)
  %cmp.le = icmp sle i64 %member.load, %call.expr
  br i1 %cmp.le, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  %var.load5 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr6 = getelementptr %struct.String, %struct.String* %var.load5, i32 0, i32 1
  %var.load7 = load i8*, i8** %str2, align 8
  %var.load8 = load i8*, i8** %str2, align 8
  %call.expr9 = call i64 @"str::c_size"(i8* %var.load8)
  %bin.mul = mul i64 %call.expr9, 2
  store i64 %bin.mul, i64* %member.ptr6, align 8
  %var.load10 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr11 = getelementptr %struct.String, %struct.String* %var.load10, i32 0, i32 2
  %member.load12 = load i8*, i8** %member.ptr11, align 8
  call void @free(i8* %member.load12)
  %var.load13 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr14 = getelementptr %struct.String, %struct.String* %var.load13, i32 0, i32 2
  %var.load15 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr16 = getelementptr %struct.String, %struct.String* %var.load15, i32 0, i32 1
  %member.load17 = load i64, i64* %member.ptr16, align 8
  %cast.int = trunc i64 %member.load17 to i32
  %call.expr18 = call i8* @malloc(i32 %cast.int)
  store i8* %call.expr18, i8** %member.ptr14, align 8
  %var.load19 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr20 = getelementptr %struct.String, %struct.String* %var.load19, i32 0, i32 2
  %member.load21 = load i8*, i8** %member.ptr20, align 8
  %cmp.eq = icmp eq i8* %member.load21, null
  br i1 %cmp.eq, label %if.then22, label %if.end23

if.end:                                           ; preds = %if.end23, %entry
  %var.load24 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr25 = getelementptr %struct.String, %struct.String* %var.load24, i32 0, i32 2
  %member.load26 = load i8*, i8** %member.ptr25, align 8
  %var.load27 = load i8*, i8** %str2, align 8
  %var.load28 = load i8*, i8** %str2, align 8
  %var.load29 = load i8*, i8** %str2, align 8
  %call.expr30 = call i64 @"str::size"(i8* %var.load29)
  %cast.int31 = trunc i64 %call.expr30 to i32
  %call.expr32 = call i8* @memcpy(i8* %member.load26, i8* %var.load27, i32 %cast.int31)
  %var.load33 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr34 = getelementptr %struct.String, %struct.String* %var.load33, i32 0, i32 0
  %var.load35 = load i8*, i8** %str2, align 8
  %var.load36 = load i8*, i8** %str2, align 8
  %call.expr37 = call i64 @"str::size"(i8* %var.load36)
  store i64 %call.expr37, i64* %member.ptr34, align 8
  ret void

if.then22:                                        ; preds = %if.then
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([56 x i8], [56 x i8]* @const.str.5, i32 0, i32 0))
  call void @exit(i32 1)
  br label %if.end23

if.end23:                                         ; preds = %if.then22, %if.then
  br label %if.end
}

define void @"String::push"(%struct.String* byref %self, i8 %ch) {
entry:
  %ch2 = alloca i8, align 1
  %self1 = alloca %struct.String*, align 8
  store %struct.String* %self, %struct.String** %self1, align 8
  store i8 %ch, i8* %ch2, align 1
  %var.load = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr = getelementptr %struct.String, %struct.String* %var.load, i32 0, i32 1
  %member.load = load i64, i64* %member.ptr, align 8
  %var.load3 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr4 = getelementptr %struct.String, %struct.String* %var.load3, i32 0, i32 0
  %member.load5 = load i64, i64* %member.ptr4, align 8
  %bin.add = add i64 %member.load5, 1
  %cmp.le = icmp sle i64 %member.load, %bin.add
  br i1 %cmp.le, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  %var.load6 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr7 = getelementptr %struct.String, %struct.String* %var.load6, i32 0, i32 1
  %var.load8 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr9 = getelementptr %struct.String, %struct.String* %var.load8, i32 0, i32 0
  %member.load10 = load i64, i64* %member.ptr9, align 8
  %bin.add11 = add i64 %member.load10, 1
  %bin.mul = mul i64 %bin.add11, 2
  store i64 %bin.mul, i64* %member.ptr7, align 8
  %var.load12 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr13 = getelementptr %struct.String, %struct.String* %var.load12, i32 0, i32 2
  %var.load14 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr15 = getelementptr %struct.String, %struct.String* %var.load14, i32 0, i32 2
  %member.load16 = load i8*, i8** %member.ptr15, align 8
  %var.load17 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr18 = getelementptr %struct.String, %struct.String* %var.load17, i32 0, i32 1
  %member.load19 = load i64, i64* %member.ptr18, align 8
  %call.expr = call i8* @realloc(i8* %member.load16, i64 %member.load19)
  store i8* %call.expr, i8** %member.ptr13, align 8
  %var.load20 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr21 = getelementptr %struct.String, %struct.String* %var.load20, i32 0, i32 2
  %member.load22 = load i8*, i8** %member.ptr21, align 8
  %cmp.eq = icmp eq i8* %member.load22, null
  br i1 %cmp.eq, label %if.then23, label %if.end24

if.end:                                           ; preds = %if.end24, %entry
  %var.load25 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr26 = getelementptr %struct.String, %struct.String* %var.load25, i32 0, i32 2
  %subscript.ptr.load = load i8*, i8** %member.ptr26, align 8
  %var.load27 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr28 = getelementptr %struct.String, %struct.String* %var.load27, i32 0, i32 0
  %member.load29 = load i64, i64* %member.ptr28, align 8
  %subscript.ptr = getelementptr i8, i8* %subscript.ptr.load, i64 %member.load29
  %var.load30 = load i8, i8* %ch2, align 1
  store i8 %var.load30, i8* %subscript.ptr, align 1
  %var.load31 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr32 = getelementptr %struct.String, %struct.String* %var.load31, i32 0, i32 0
  %var.load33 = load %struct.String*, %struct.String** %self1, align 8
  %member.ptr34 = getelementptr %struct.String, %struct.String* %var.load33, i32 0, i32 0
  %member.load35 = load i64, i64* %member.ptr34, align 8
  %bin.add36 = add i64 %member.load35, 1
  store i64 %bin.add36, i64* %member.ptr32, align 8
  ret void

if.then23:                                        ; preds = %if.then
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([56 x i8], [56 x i8]* @const.str.6, i32 0, i32 0))
  call void @exit(i32 1)
  br label %if.end24

if.end24:                                         ; preds = %if.then23, %if.then
  br label %if.end
}

define i1 @"String::__eq__"(%struct.String %lhs, %struct.String %rhs) {
entry:
  %ctr = alloca i64, align 8
  %rhs2 = alloca %struct.String, align 8
  %lhs1 = alloca %struct.String, align 8
  store %struct.String %lhs, %struct.String* %lhs1, align 8
  store %struct.String %rhs, %struct.String* %rhs2, align 8
  store i64 0, i64* %ctr, align 8
  %var.load = load %struct.String, %struct.String* %lhs1, align 8
  %var.load3 = load %struct.String, %struct.String* %lhs1, align 8
  %call.expr = call i64 @"String::size"(%struct.String %var.load3)
  %var.load4 = load %struct.String, %struct.String* %rhs2, align 8
  %var.load5 = load %struct.String, %struct.String* %rhs2, align 8
  %call.expr6 = call i64 @"String::size"(%struct.String %var.load5)
  %cmp.ne = icmp ne i64 %call.expr, %call.expr6
  br i1 %cmp.ne, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  ret i1 false
  br label %if.end

if.end:                                           ; preds = %if.then, %entry
  br label %while.cond

while.cond:                                       ; preds = %if.end19, %if.end
  %var.load7 = load i64, i64* %ctr, align 8
  %var.load8 = load %struct.String, %struct.String* %lhs1, align 8
  %var.load9 = load %struct.String, %struct.String* %lhs1, align 8
  %call.expr10 = call i64 @"String::size"(%struct.String %var.load9)
  %cmp.lt = icmp slt i64 %var.load7, %call.expr10
  br i1 %cmp.lt, label %while.loop, label %while.end

while.loop:                                       ; preds = %while.cond
  %member.ptr = getelementptr %struct.String, %struct.String* %lhs1, i32 0, i32 2
  %subscript.ptr.load = load i8*, i8** %member.ptr, align 8
  %var.load11 = load i64, i64* %ctr, align 8
  %subscript.ptr = getelementptr i8, i8* %subscript.ptr.load, i64 %var.load11
  %subscript.load = load i8, i8* %subscript.ptr, align 1
  %member.ptr12 = getelementptr %struct.String, %struct.String* %rhs2, i32 0, i32 2
  %subscript.ptr.load13 = load i8*, i8** %member.ptr12, align 8
  %var.load14 = load i64, i64* %ctr, align 8
  %subscript.ptr15 = getelementptr i8, i8* %subscript.ptr.load13, i64 %var.load14
  %subscript.load16 = load i8, i8* %subscript.ptr15, align 1
  %cmp.ne17 = icmp ne i8 %subscript.load, %subscript.load16
  br i1 %cmp.ne17, label %if.then18, label %if.end19

while.end:                                        ; preds = %while.cond
  ret i1 true

if.then18:                                        ; preds = %while.loop
  ret i1 false
  br label %if.end19

if.end19:                                         ; preds = %if.then18, %while.loop
  %var.load20 = load i64, i64* %ctr, align 8
  %bin.add = add i64 %var.load20, 1
  store i64 %bin.add, i64* %ctr, align 8
  br label %while.cond
}

define i1 @"String::__ne__"(%struct.String %lhs, %struct.String %rhs) {
entry:
  %rhs2 = alloca %struct.String, align 8
  %lhs1 = alloca %struct.String, align 8
  store %struct.String %lhs, %struct.String* %lhs1, align 8
  store %struct.String %rhs, %struct.String* %rhs2, align 8
  %var.load = load %struct.String, %struct.String* %lhs1, align 8
  %var.load3 = load %struct.String, %struct.String* %rhs2, align 8
  %call.overload = call i1 @"String::__eq__"(%struct.String %var.load, %struct.String %var.load3)
  %logical.not = icmp eq i1 %call.overload, false
  ret i1 %logical.not
}

define i32 @main() {
entry:
  %n = alloca i64, align 8
  %hex = alloca i64, align 8
  %dec = alloca i64, align 8
  %bin = alloca i64, align 8
  store i64 25403, i64* %bin, align 8
  store i64 25403, i64* %dec, align 8
  store i64 25403, i64* %hex, align 8
  store i64 25403, i64* %n, align 8
  %var.load = load i64, i64* %bin, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([13 x i8], [13 x i8]* @const.str.7, i32 0, i32 0), i64 %var.load)
  %var.load1 = load i64, i64* %dec, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([13 x i8], [13 x i8]* @const.str.8, i32 0, i32 0), i64 %var.load1)
  %var.load2 = load i64, i64* %hex, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([13 x i8], [13 x i8]* @const.str.9, i32 0, i32 0), i64 %var.load2)
  %var.load3 = load i64, i64* %n, align 8
  call void (i8*, ...) @Println(i8* getelementptr inbounds ([13 x i8], [13 x i8]* @const.str.10, i32 0, i32 0), i64 %var.load3)
  ret i32 0
}

!llvm.module.flags = !{!0, !1}

!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 7, !"PIC Level", i32 2}
