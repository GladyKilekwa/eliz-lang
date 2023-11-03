; ModuleID = 'snake.c'
source_filename = "snake.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

%struct.Food = type { %struct.Vector2, %struct.Vector2, i8, %struct.Color }
%struct.Vector2 = type { float, float }
%struct.Color = type { i8, i8, i8, i8 }
%struct.Snake = type { %struct.Vector2, %struct.Vector2, %struct.Vector2, %struct.Color }

@screenWidth = dso_local constant i32 800, align 4
@screenHeight = dso_local constant i32 450, align 4
@framesCounter = dso_local global i32 0, align 4
@gameOver = dso_local global i8 0, align 1
@pause = dso_local global i8 0, align 1
@fruit = dso_local global %struct.Food zeroinitializer, align 4
@snake = dso_local global [256 x %struct.Snake] zeroinitializer, align 16
@snakePosition = dso_local global [256 x %struct.Vector2] zeroinitializer, align 16
@allowMove = dso_local global i8 0, align 1
@offset = dso_local global %struct.Vector2 zeroinitializer, align 4
@counterTail = dso_local global i32 0, align 4
@.str = private unnamed_addr constant [12 x i8] c"GAME PAUSED\00", align 1
@.str.1 = private unnamed_addr constant [28 x i8] c"PRESS [ENTER] TO PLAY AGAIN\00", align 1

; Function Attrs: noinline nounwind optnone uwtable
define dso_local void @InitGame() #0 {
  %1 = alloca i32, align 4
  %2 = alloca %struct.Vector2, align 4
  %3 = alloca %struct.Vector2, align 4
  %4 = alloca %struct.Vector2, align 4
  %5 = alloca %struct.Color, align 1
  %6 = alloca %struct.Color, align 1
  %7 = alloca i32, align 4
  %8 = alloca %struct.Vector2, align 4
  %9 = alloca %struct.Vector2, align 4
  %10 = alloca %struct.Color, align 1
  store i32 0, i32* @framesCounter, align 4
  store i8 0, i8* @gameOver, align 1
  store i8 0, i8* @pause, align 1
  store i32 1, i32* @counterTail, align 4
  store i8 0, i8* @allowMove, align 1
  store float 2.500000e+01, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 0), align 4
  store float 1.600000e+01, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 1), align 4
  store i32 0, i32* %1, align 4
  br label %11

11:                                               ; preds = %68, %0
  %12 = load i32, i32* %1, align 4
  %13 = icmp slt i32 %12, 256
  br i1 %13, label %14, label %71

14:                                               ; preds = %11
  %15 = load i32, i32* %1, align 4
  %16 = sext i32 %15 to i64
  %17 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %16
  %18 = getelementptr inbounds %struct.Snake, %struct.Snake* %17, i32 0, i32 0
  %19 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %2, i32 0, i32 0
  %20 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 0), align 4
  %21 = fdiv float %20, 2.000000e+00
  store float %21, float* %19, align 4
  %22 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %2, i32 0, i32 1
  %23 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 1), align 4
  %24 = fdiv float %23, 2.000000e+00
  store float %24, float* %22, align 4
  %25 = bitcast %struct.Vector2* %18 to i8*
  %26 = bitcast %struct.Vector2* %2 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 %25, i8* align 4 %26, i64 8, i1 false)
  %27 = load i32, i32* %1, align 4
  %28 = sext i32 %27 to i64
  %29 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %28
  %30 = getelementptr inbounds %struct.Snake, %struct.Snake* %29, i32 0, i32 1
  %31 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %3, i32 0, i32 0
  store float 3.100000e+01, float* %31, align 4
  %32 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %3, i32 0, i32 1
  store float 3.100000e+01, float* %32, align 4
  %33 = bitcast %struct.Vector2* %30 to i8*
  %34 = bitcast %struct.Vector2* %3 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 %33, i8* align 4 %34, i64 8, i1 false)
  %35 = load i32, i32* %1, align 4
  %36 = sext i32 %35 to i64
  %37 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %36
  %38 = getelementptr inbounds %struct.Snake, %struct.Snake* %37, i32 0, i32 2
  %39 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %4, i32 0, i32 0
  store float 3.100000e+01, float* %39, align 4
  %40 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %4, i32 0, i32 1
  store float 0.000000e+00, float* %40, align 4
  %41 = bitcast %struct.Vector2* %38 to i8*
  %42 = bitcast %struct.Vector2* %4 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 %41, i8* align 4 %42, i64 8, i1 false)
  %43 = load i32, i32* %1, align 4
  %44 = icmp eq i32 %43, 0
  br i1 %44, label %45, label %56

45:                                               ; preds = %14
  %46 = load i32, i32* %1, align 4
  %47 = sext i32 %46 to i64
  %48 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %47
  %49 = getelementptr inbounds %struct.Snake, %struct.Snake* %48, i32 0, i32 3
  %50 = getelementptr inbounds %struct.Color, %struct.Color* %5, i32 0, i32 0
  store i8 0, i8* %50, align 1
  %51 = getelementptr inbounds %struct.Color, %struct.Color* %5, i32 0, i32 1
  store i8 82, i8* %51, align 1
  %52 = getelementptr inbounds %struct.Color, %struct.Color* %5, i32 0, i32 2
  store i8 -84, i8* %52, align 1
  %53 = getelementptr inbounds %struct.Color, %struct.Color* %5, i32 0, i32 3
  store i8 -1, i8* %53, align 1
  %54 = bitcast %struct.Color* %49 to i8*
  %55 = bitcast %struct.Color* %5 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 %54, i8* align 1 %55, i64 4, i1 false)
  br label %67

56:                                               ; preds = %14
  %57 = load i32, i32* %1, align 4
  %58 = sext i32 %57 to i64
  %59 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %58
  %60 = getelementptr inbounds %struct.Snake, %struct.Snake* %59, i32 0, i32 3
  %61 = getelementptr inbounds %struct.Color, %struct.Color* %6, i32 0, i32 0
  store i8 0, i8* %61, align 1
  %62 = getelementptr inbounds %struct.Color, %struct.Color* %6, i32 0, i32 1
  store i8 121, i8* %62, align 1
  %63 = getelementptr inbounds %struct.Color, %struct.Color* %6, i32 0, i32 2
  store i8 -15, i8* %63, align 1
  %64 = getelementptr inbounds %struct.Color, %struct.Color* %6, i32 0, i32 3
  store i8 -1, i8* %64, align 1
  %65 = bitcast %struct.Color* %60 to i8*
  %66 = bitcast %struct.Color* %6 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 %65, i8* align 1 %66, i64 4, i1 false)
  br label %67

67:                                               ; preds = %56, %45
  br label %68

68:                                               ; preds = %67
  %69 = load i32, i32* %1, align 4
  %70 = add nsw i32 %69, 1
  store i32 %70, i32* %1, align 4
  br label %11, !llvm.loop !6

71:                                               ; preds = %11
  store i32 0, i32* %7, align 4
  br label %72

72:                                               ; preds = %83, %71
  %73 = load i32, i32* %7, align 4
  %74 = icmp slt i32 %73, 256
  br i1 %74, label %75, label %86

75:                                               ; preds = %72
  %76 = load i32, i32* %7, align 4
  %77 = sext i32 %76 to i64
  %78 = getelementptr inbounds [256 x %struct.Vector2], [256 x %struct.Vector2]* @snakePosition, i64 0, i64 %77
  %79 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %8, i32 0, i32 0
  store float 0.000000e+00, float* %79, align 4
  %80 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %8, i32 0, i32 1
  store float 0.000000e+00, float* %80, align 4
  %81 = bitcast %struct.Vector2* %78 to i8*
  %82 = bitcast %struct.Vector2* %8 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 8 %81, i8* align 4 %82, i64 8, i1 false)
  br label %83

83:                                               ; preds = %75
  %84 = load i32, i32* %7, align 4
  %85 = add nsw i32 %84, 1
  store i32 %85, i32* %7, align 4
  br label %72, !llvm.loop !8

86:                                               ; preds = %72
  %87 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %9, i32 0, i32 0
  store float 3.100000e+01, float* %87, align 4
  %88 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %9, i32 0, i32 1
  store float 3.100000e+01, float* %88, align 4
  %89 = bitcast %struct.Vector2* %9 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 bitcast (%struct.Vector2* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 1) to i8*), i8* align 4 %89, i64 8, i1 false)
  %90 = getelementptr inbounds %struct.Color, %struct.Color* %10, i32 0, i32 0
  store i8 102, i8* %90, align 1
  %91 = getelementptr inbounds %struct.Color, %struct.Color* %10, i32 0, i32 1
  store i8 -65, i8* %91, align 1
  %92 = getelementptr inbounds %struct.Color, %struct.Color* %10, i32 0, i32 2
  store i8 -1, i8* %92, align 1
  %93 = getelementptr inbounds %struct.Color, %struct.Color* %10, i32 0, i32 3
  store i8 -1, i8* %93, align 1
  %94 = bitcast %struct.Color* %10 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 1 getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 3, i32 0), i8* align 1 %94, i64 4, i1 false)
  store i8 0, i8* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 2), align 4
  ret void
}

; Function Attrs: argmemonly nofree nounwind willreturn
declare void @llvm.memcpy.p0i8.p0i8.i64(i8* noalias nocapture writeonly, i8* noalias nocapture readonly, i64, i1 immarg) #1

; Function Attrs: noinline nounwind optnone uwtable
define dso_local void @UpdateGame() #0 {
  %1 = alloca %struct.Vector2, align 4
  %2 = alloca %struct.Vector2, align 4
  %3 = alloca %struct.Vector2, align 4
  %4 = alloca %struct.Vector2, align 4
  %5 = alloca i32, align 4
  %6 = alloca i32, align 4
  %7 = alloca i32, align 4
  %8 = alloca %struct.Vector2, align 4
  %9 = alloca i32, align 4
  %10 = alloca %struct.Vector2, align 4
  %11 = load i8, i8* @gameOver, align 1
  %12 = trunc i8 %11 to i1
  br i1 %12, label %275, label %13

13:                                               ; preds = %0
  %14 = call zeroext i1 @IsKeyPressed(i32 noundef 80)
  br i1 %14, label %15, label %20

15:                                               ; preds = %13
  %16 = load i8, i8* @pause, align 1
  %17 = trunc i8 %16 to i1
  %18 = xor i1 %17, true
  %19 = zext i1 %18 to i8
  store i8 %19, i8* @pause, align 1
  br label %20

20:                                               ; preds = %15, %13
  %21 = load i8, i8* @pause, align 1
  %22 = trunc i8 %21 to i1
  br i1 %22, label %274, label %23

23:                                               ; preds = %20
  %24 = call zeroext i1 @IsKeyPressed(i32 noundef 262)
  br i1 %24, label %25, label %35

25:                                               ; preds = %23
  %26 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 2, i32 0), align 16
  %27 = fcmp oeq float %26, 0.000000e+00
  br i1 %27, label %28, label %35

28:                                               ; preds = %25
  %29 = load i8, i8* @allowMove, align 1
  %30 = trunc i8 %29 to i1
  br i1 %30, label %31, label %35

31:                                               ; preds = %28
  %32 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %1, i32 0, i32 0
  store float 3.100000e+01, float* %32, align 4
  %33 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %1, i32 0, i32 1
  store float 0.000000e+00, float* %33, align 4
  %34 = bitcast %struct.Vector2* %1 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 16 bitcast (%struct.Vector2* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 2) to i8*), i8* align 4 %34, i64 8, i1 false)
  store i8 0, i8* @allowMove, align 1
  br label %35

35:                                               ; preds = %31, %28, %25, %23
  %36 = call zeroext i1 @IsKeyPressed(i32 noundef 263)
  br i1 %36, label %37, label %47

37:                                               ; preds = %35
  %38 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 2, i32 0), align 16
  %39 = fcmp oeq float %38, 0.000000e+00
  br i1 %39, label %40, label %47

40:                                               ; preds = %37
  %41 = load i8, i8* @allowMove, align 1
  %42 = trunc i8 %41 to i1
  br i1 %42, label %43, label %47

43:                                               ; preds = %40
  %44 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %2, i32 0, i32 0
  store float -3.100000e+01, float* %44, align 4
  %45 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %2, i32 0, i32 1
  store float 0.000000e+00, float* %45, align 4
  %46 = bitcast %struct.Vector2* %2 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 16 bitcast (%struct.Vector2* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 2) to i8*), i8* align 4 %46, i64 8, i1 false)
  store i8 0, i8* @allowMove, align 1
  br label %47

47:                                               ; preds = %43, %40, %37, %35
  %48 = call zeroext i1 @IsKeyPressed(i32 noundef 265)
  br i1 %48, label %49, label %59

49:                                               ; preds = %47
  %50 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 2, i32 1), align 4
  %51 = fcmp oeq float %50, 0.000000e+00
  br i1 %51, label %52, label %59

52:                                               ; preds = %49
  %53 = load i8, i8* @allowMove, align 1
  %54 = trunc i8 %53 to i1
  br i1 %54, label %55, label %59

55:                                               ; preds = %52
  %56 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %3, i32 0, i32 0
  store float 0.000000e+00, float* %56, align 4
  %57 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %3, i32 0, i32 1
  store float -3.100000e+01, float* %57, align 4
  %58 = bitcast %struct.Vector2* %3 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 16 bitcast (%struct.Vector2* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 2) to i8*), i8* align 4 %58, i64 8, i1 false)
  store i8 0, i8* @allowMove, align 1
  br label %59

59:                                               ; preds = %55, %52, %49, %47
  %60 = call zeroext i1 @IsKeyPressed(i32 noundef 264)
  br i1 %60, label %61, label %71

61:                                               ; preds = %59
  %62 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 2, i32 1), align 4
  %63 = fcmp oeq float %62, 0.000000e+00
  br i1 %63, label %64, label %71

64:                                               ; preds = %61
  %65 = load i8, i8* @allowMove, align 1
  %66 = trunc i8 %65 to i1
  br i1 %66, label %67, label %71

67:                                               ; preds = %64
  %68 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %4, i32 0, i32 0
  store float 0.000000e+00, float* %68, align 4
  %69 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %4, i32 0, i32 1
  store float 3.100000e+01, float* %69, align 4
  %70 = bitcast %struct.Vector2* %4 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 16 bitcast (%struct.Vector2* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 2) to i8*), i8* align 4 %70, i64 8, i1 false)
  store i8 0, i8* @allowMove, align 1
  br label %71

71:                                               ; preds = %67, %64, %61, %59
  store i32 0, i32* %5, align 4
  br label %72

72:                                               ; preds = %86, %71
  %73 = load i32, i32* %5, align 4
  %74 = load i32, i32* @counterTail, align 4
  %75 = icmp slt i32 %73, %74
  br i1 %75, label %76, label %89

76:                                               ; preds = %72
  %77 = load i32, i32* %5, align 4
  %78 = sext i32 %77 to i64
  %79 = getelementptr inbounds [256 x %struct.Vector2], [256 x %struct.Vector2]* @snakePosition, i64 0, i64 %78
  %80 = load i32, i32* %5, align 4
  %81 = sext i32 %80 to i64
  %82 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %81
  %83 = getelementptr inbounds %struct.Snake, %struct.Snake* %82, i32 0, i32 0
  %84 = bitcast %struct.Vector2* %79 to i8*
  %85 = bitcast %struct.Vector2* %83 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 8 %84, i8* align 4 %85, i64 8, i1 false)
  br label %86

86:                                               ; preds = %76
  %87 = load i32, i32* %5, align 4
  %88 = add nsw i32 %87, 1
  store i32 %88, i32* %5, align 4
  br label %72, !llvm.loop !9

89:                                               ; preds = %72
  %90 = load i32, i32* @framesCounter, align 4
  %91 = srem i32 %90, 5
  %92 = icmp eq i32 %91, 0
  br i1 %92, label %93, label %124

93:                                               ; preds = %89
  store i32 0, i32* %6, align 4
  br label %94

94:                                               ; preds = %120, %93
  %95 = load i32, i32* %6, align 4
  %96 = load i32, i32* @counterTail, align 4
  %97 = icmp slt i32 %95, %96
  br i1 %97, label %98, label %123

98:                                               ; preds = %94
  %99 = load i32, i32* %6, align 4
  %100 = icmp eq i32 %99, 0
  br i1 %100, label %101, label %108

101:                                              ; preds = %98
  %102 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 2, i32 0), align 16
  %103 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 0), align 16
  %104 = fadd float %103, %102
  store float %104, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 0), align 16
  %105 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 2, i32 1), align 4
  %106 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 1), align 4
  %107 = fadd float %106, %105
  store float %107, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 1), align 4
  store i8 1, i8* @allowMove, align 1
  br label %119

108:                                              ; preds = %98
  %109 = load i32, i32* %6, align 4
  %110 = sext i32 %109 to i64
  %111 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %110
  %112 = getelementptr inbounds %struct.Snake, %struct.Snake* %111, i32 0, i32 0
  %113 = load i32, i32* %6, align 4
  %114 = sub nsw i32 %113, 1
  %115 = sext i32 %114 to i64
  %116 = getelementptr inbounds [256 x %struct.Vector2], [256 x %struct.Vector2]* @snakePosition, i64 0, i64 %115
  %117 = bitcast %struct.Vector2* %112 to i8*
  %118 = bitcast %struct.Vector2* %116 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 %117, i8* align 8 %118, i64 8, i1 false)
  br label %119

119:                                              ; preds = %108, %101
  br label %120

120:                                              ; preds = %119
  %121 = load i32, i32* %6, align 4
  %122 = add nsw i32 %121, 1
  store i32 %122, i32* %6, align 4
  br label %94, !llvm.loop !10

123:                                              ; preds = %94
  br label %124

124:                                              ; preds = %123, %89
  %125 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 0), align 16
  %126 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 0), align 4
  %127 = fsub float 8.000000e+02, %126
  %128 = fcmp ogt float %125, %127
  br i1 %128, label %140, label %129

129:                                              ; preds = %124
  %130 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 1), align 4
  %131 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 1), align 4
  %132 = fsub float 4.500000e+02, %131
  %133 = fcmp ogt float %130, %132
  br i1 %133, label %140, label %134

134:                                              ; preds = %129
  %135 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 0), align 16
  %136 = fcmp olt float %135, 0.000000e+00
  br i1 %136, label %140, label %137

137:                                              ; preds = %134
  %138 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 1), align 4
  %139 = fcmp olt float %138, 0.000000e+00
  br i1 %139, label %140, label %141

140:                                              ; preds = %137, %134, %129, %124
  store i8 1, i8* @gameOver, align 1
  br label %141

141:                                              ; preds = %140, %137
  store i32 1, i32* %7, align 4
  br label %142

142:                                              ; preds = %166, %141
  %143 = load i32, i32* %7, align 4
  %144 = load i32, i32* @counterTail, align 4
  %145 = icmp slt i32 %143, %144
  br i1 %145, label %146, label %169

146:                                              ; preds = %142
  %147 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 0), align 16
  %148 = load i32, i32* %7, align 4
  %149 = sext i32 %148 to i64
  %150 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %149
  %151 = getelementptr inbounds %struct.Snake, %struct.Snake* %150, i32 0, i32 0
  %152 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %151, i32 0, i32 0
  %153 = load float, float* %152, align 4
  %154 = fcmp oeq float %147, %153
  br i1 %154, label %155, label %165

155:                                              ; preds = %146
  %156 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 1), align 4
  %157 = load i32, i32* %7, align 4
  %158 = sext i32 %157 to i64
  %159 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %158
  %160 = getelementptr inbounds %struct.Snake, %struct.Snake* %159, i32 0, i32 0
  %161 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %160, i32 0, i32 1
  %162 = load float, float* %161, align 4
  %163 = fcmp oeq float %156, %162
  br i1 %163, label %164, label %165

164:                                              ; preds = %155
  store i8 1, i8* @gameOver, align 1
  br label %165

165:                                              ; preds = %164, %155, %146
  br label %166

166:                                              ; preds = %165
  %167 = load i32, i32* %7, align 4
  %168 = add nsw i32 %167, 1
  store i32 %168, i32* %7, align 4
  br label %142, !llvm.loop !11

169:                                              ; preds = %142
  %170 = load i8, i8* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 2), align 4
  %171 = trunc i8 %170 to i1
  br i1 %171, label %234, label %172

172:                                              ; preds = %169
  store i8 1, i8* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 2), align 4
  %173 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %8, i32 0, i32 0
  %174 = call i32 @GetRandomValue(i32 noundef 0, i32 noundef 24)
  %175 = mul nsw i32 %174, 31
  %176 = sitofp i32 %175 to float
  %177 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 0), align 4
  %178 = fdiv float %177, 2.000000e+00
  %179 = fadd float %176, %178
  store float %179, float* %173, align 4
  %180 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %8, i32 0, i32 1
  %181 = call i32 @GetRandomValue(i32 noundef 0, i32 noundef 13)
  %182 = mul nsw i32 %181, 31
  %183 = sitofp i32 %182 to float
  %184 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 1), align 4
  %185 = fdiv float %184, 2.000000e+00
  %186 = fadd float %183, %185
  store float %186, float* %180, align 4
  %187 = bitcast %struct.Vector2* %8 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 bitcast (%struct.Food* @fruit to i8*), i8* align 4 %187, i64 8, i1 false)
  store i32 0, i32* %9, align 4
  br label %188

188:                                              ; preds = %230, %172
  %189 = load i32, i32* %9, align 4
  %190 = load i32, i32* @counterTail, align 4
  %191 = icmp slt i32 %189, %190
  br i1 %191, label %192, label %233

192:                                              ; preds = %188
  br label %193

193:                                              ; preds = %213, %192
  %194 = load float, float* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 0, i32 0), align 4
  %195 = load i32, i32* %9, align 4
  %196 = sext i32 %195 to i64
  %197 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %196
  %198 = getelementptr inbounds %struct.Snake, %struct.Snake* %197, i32 0, i32 0
  %199 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %198, i32 0, i32 0
  %200 = load float, float* %199, align 4
  %201 = fcmp oeq float %194, %200
  br i1 %201, label %202, label %211

202:                                              ; preds = %193
  %203 = load float, float* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 0, i32 1), align 4
  %204 = load i32, i32* %9, align 4
  %205 = sext i32 %204 to i64
  %206 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %205
  %207 = getelementptr inbounds %struct.Snake, %struct.Snake* %206, i32 0, i32 0
  %208 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %207, i32 0, i32 1
  %209 = load float, float* %208, align 4
  %210 = fcmp oeq float %203, %209
  br label %211

211:                                              ; preds = %202, %193
  %212 = phi i1 [ false, %193 ], [ %210, %202 ]
  br i1 %212, label %213, label %229

213:                                              ; preds = %211
  %214 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %10, i32 0, i32 0
  %215 = call i32 @GetRandomValue(i32 noundef 0, i32 noundef 24)
  %216 = mul nsw i32 %215, 31
  %217 = sitofp i32 %216 to float
  %218 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 0), align 4
  %219 = fdiv float %218, 2.000000e+00
  %220 = fadd float %217, %219
  store float %220, float* %214, align 4
  %221 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %10, i32 0, i32 1
  %222 = call i32 @GetRandomValue(i32 noundef 0, i32 noundef 13)
  %223 = mul nsw i32 %222, 31
  %224 = sitofp i32 %223 to float
  %225 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 1), align 4
  %226 = fdiv float %225, 2.000000e+00
  %227 = fadd float %224, %226
  store float %227, float* %221, align 4
  %228 = bitcast %struct.Vector2* %10 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 bitcast (%struct.Food* @fruit to i8*), i8* align 4 %228, i64 8, i1 false)
  store i32 0, i32* %9, align 4
  br label %193, !llvm.loop !12

229:                                              ; preds = %211
  br label %230

230:                                              ; preds = %229
  %231 = load i32, i32* %9, align 4
  %232 = add nsw i32 %231, 1
  store i32 %232, i32* %9, align 4
  br label %188, !llvm.loop !13

233:                                              ; preds = %188
  br label %234

234:                                              ; preds = %233, %169
  %235 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 0), align 16
  %236 = load float, float* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 0, i32 0), align 4
  %237 = load float, float* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 1, i32 0), align 4
  %238 = fadd float %236, %237
  %239 = fcmp olt float %235, %238
  br i1 %239, label %240, label %271

240:                                              ; preds = %234
  %241 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 0), align 16
  %242 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 1, i32 0), align 8
  %243 = fadd float %241, %242
  %244 = load float, float* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 0, i32 0), align 4
  %245 = fcmp ogt float %243, %244
  br i1 %245, label %246, label %271

246:                                              ; preds = %240
  %247 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 1), align 4
  %248 = load float, float* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 0, i32 1), align 4
  %249 = load float, float* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 1, i32 1), align 4
  %250 = fadd float %248, %249
  %251 = fcmp olt float %247, %250
  br i1 %251, label %252, label %271

252:                                              ; preds = %246
  %253 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 0, i32 1), align 4
  %254 = load float, float* getelementptr inbounds ([256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 0, i32 1, i32 1), align 4
  %255 = fadd float %253, %254
  %256 = load float, float* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 0, i32 1), align 4
  %257 = fcmp ogt float %255, %256
  br i1 %257, label %258, label %271

258:                                              ; preds = %252
  %259 = load i32, i32* @counterTail, align 4
  %260 = sext i32 %259 to i64
  %261 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %260
  %262 = getelementptr inbounds %struct.Snake, %struct.Snake* %261, i32 0, i32 0
  %263 = load i32, i32* @counterTail, align 4
  %264 = sub nsw i32 %263, 1
  %265 = sext i32 %264 to i64
  %266 = getelementptr inbounds [256 x %struct.Vector2], [256 x %struct.Vector2]* @snakePosition, i64 0, i64 %265
  %267 = bitcast %struct.Vector2* %262 to i8*
  %268 = bitcast %struct.Vector2* %266 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 %267, i8* align 8 %268, i64 8, i1 false)
  %269 = load i32, i32* @counterTail, align 4
  %270 = add nsw i32 %269, 1
  store i32 %270, i32* @counterTail, align 4
  store i8 0, i8* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 2), align 4
  br label %271

271:                                              ; preds = %258, %252, %246, %240, %234
  %272 = load i32, i32* @framesCounter, align 4
  %273 = add nsw i32 %272, 1
  store i32 %273, i32* @framesCounter, align 4
  br label %274

274:                                              ; preds = %271, %20
  br label %279

275:                                              ; preds = %0
  %276 = call zeroext i1 @IsKeyPressed(i32 noundef 257)
  br i1 %276, label %277, label %278

277:                                              ; preds = %275
  call void @InitGame()
  store i8 0, i8* @gameOver, align 1
  br label %278

278:                                              ; preds = %277, %275
  br label %279

279:                                              ; preds = %278, %274
  ret void
}

declare zeroext i1 @IsKeyPressed(i32 noundef) #2

declare i32 @GetRandomValue(i32 noundef, i32 noundef) #2

; Function Attrs: noinline nounwind optnone uwtable
define dso_local void @DrawGame() #3 {
  %1 = alloca %struct.Color, align 1
  %2 = alloca i32, align 4
  %3 = alloca %struct.Vector2, align 4
  %4 = alloca %struct.Vector2, align 4
  %5 = alloca %struct.Color, align 1
  %6 = alloca i32, align 4
  %7 = alloca %struct.Vector2, align 4
  %8 = alloca %struct.Vector2, align 4
  %9 = alloca %struct.Color, align 1
  %10 = alloca i32, align 4
  %11 = alloca %struct.Color, align 1
  %12 = alloca %struct.Color, align 1
  call void @BeginDrawing()
  %13 = getelementptr inbounds %struct.Color, %struct.Color* %1, i32 0, i32 0
  store i8 -11, i8* %13, align 1
  %14 = getelementptr inbounds %struct.Color, %struct.Color* %1, i32 0, i32 1
  store i8 -11, i8* %14, align 1
  %15 = getelementptr inbounds %struct.Color, %struct.Color* %1, i32 0, i32 2
  store i8 -11, i8* %15, align 1
  %16 = getelementptr inbounds %struct.Color, %struct.Color* %1, i32 0, i32 3
  store i8 -1, i8* %16, align 1
  %17 = bitcast %struct.Color* %1 to i32*
  %18 = load i32, i32* %17, align 1
  call void @ClearBackground(i32 %18)
  %19 = load i8, i8* @gameOver, align 1
  %20 = trunc i8 %19 to i1
  br i1 %20, label %143, label %21

21:                                               ; preds = %0
  store i32 0, i32* %2, align 4
  br label %22

22:                                               ; preds = %57, %21
  %23 = load i32, i32* %2, align 4
  %24 = icmp slt i32 %23, 26
  br i1 %24, label %25, label %60

25:                                               ; preds = %22
  %26 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %3, i32 0, i32 0
  %27 = load i32, i32* %2, align 4
  %28 = mul nsw i32 31, %27
  %29 = sitofp i32 %28 to float
  %30 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 0), align 4
  %31 = fdiv float %30, 2.000000e+00
  %32 = fadd float %29, %31
  store float %32, float* %26, align 4
  %33 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %3, i32 0, i32 1
  %34 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 1), align 4
  %35 = fdiv float %34, 2.000000e+00
  store float %35, float* %33, align 4
  %36 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %4, i32 0, i32 0
  %37 = load i32, i32* %2, align 4
  %38 = mul nsw i32 31, %37
  %39 = sitofp i32 %38 to float
  %40 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 0), align 4
  %41 = fdiv float %40, 2.000000e+00
  %42 = fadd float %39, %41
  store float %42, float* %36, align 4
  %43 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %4, i32 0, i32 1
  %44 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 1), align 4
  %45 = fdiv float %44, 2.000000e+00
  %46 = fsub float 4.500000e+02, %45
  store float %46, float* %43, align 4
  %47 = getelementptr inbounds %struct.Color, %struct.Color* %5, i32 0, i32 0
  store i8 -56, i8* %47, align 1
  %48 = getelementptr inbounds %struct.Color, %struct.Color* %5, i32 0, i32 1
  store i8 -56, i8* %48, align 1
  %49 = getelementptr inbounds %struct.Color, %struct.Color* %5, i32 0, i32 2
  store i8 -56, i8* %49, align 1
  %50 = getelementptr inbounds %struct.Color, %struct.Color* %5, i32 0, i32 3
  store i8 -1, i8* %50, align 1
  %51 = bitcast %struct.Vector2* %3 to <2 x float>*
  %52 = load <2 x float>, <2 x float>* %51, align 4
  %53 = bitcast %struct.Vector2* %4 to <2 x float>*
  %54 = load <2 x float>, <2 x float>* %53, align 4
  %55 = bitcast %struct.Color* %5 to i32*
  %56 = load i32, i32* %55, align 1
  call void @DrawLineV(<2 x float> %52, <2 x float> %54, i32 %56)
  br label %57

57:                                               ; preds = %25
  %58 = load i32, i32* %2, align 4
  %59 = add nsw i32 %58, 1
  store i32 %59, i32* %2, align 4
  br label %22, !llvm.loop !14

60:                                               ; preds = %22
  store i32 0, i32* %6, align 4
  br label %61

61:                                               ; preds = %96, %60
  %62 = load i32, i32* %6, align 4
  %63 = icmp slt i32 %62, 15
  br i1 %63, label %64, label %99

64:                                               ; preds = %61
  %65 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %7, i32 0, i32 0
  %66 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 0), align 4
  %67 = fdiv float %66, 2.000000e+00
  store float %67, float* %65, align 4
  %68 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %7, i32 0, i32 1
  %69 = load i32, i32* %6, align 4
  %70 = mul nsw i32 31, %69
  %71 = sitofp i32 %70 to float
  %72 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 1), align 4
  %73 = fdiv float %72, 2.000000e+00
  %74 = fadd float %71, %73
  store float %74, float* %68, align 4
  %75 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %8, i32 0, i32 0
  %76 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 0), align 4
  %77 = fdiv float %76, 2.000000e+00
  %78 = fsub float 8.000000e+02, %77
  store float %78, float* %75, align 4
  %79 = getelementptr inbounds %struct.Vector2, %struct.Vector2* %8, i32 0, i32 1
  %80 = load i32, i32* %6, align 4
  %81 = mul nsw i32 31, %80
  %82 = sitofp i32 %81 to float
  %83 = load float, float* getelementptr inbounds (%struct.Vector2, %struct.Vector2* @offset, i32 0, i32 1), align 4
  %84 = fdiv float %83, 2.000000e+00
  %85 = fadd float %82, %84
  store float %85, float* %79, align 4
  %86 = getelementptr inbounds %struct.Color, %struct.Color* %9, i32 0, i32 0
  store i8 -56, i8* %86, align 1
  %87 = getelementptr inbounds %struct.Color, %struct.Color* %9, i32 0, i32 1
  store i8 -56, i8* %87, align 1
  %88 = getelementptr inbounds %struct.Color, %struct.Color* %9, i32 0, i32 2
  store i8 -56, i8* %88, align 1
  %89 = getelementptr inbounds %struct.Color, %struct.Color* %9, i32 0, i32 3
  store i8 -1, i8* %89, align 1
  %90 = bitcast %struct.Vector2* %7 to <2 x float>*
  %91 = load <2 x float>, <2 x float>* %90, align 4
  %92 = bitcast %struct.Vector2* %8 to <2 x float>*
  %93 = load <2 x float>, <2 x float>* %92, align 4
  %94 = bitcast %struct.Color* %9 to i32*
  %95 = load i32, i32* %94, align 1
  call void @DrawLineV(<2 x float> %91, <2 x float> %93, i32 %95)
  br label %96

96:                                               ; preds = %64
  %97 = load i32, i32* %6, align 4
  %98 = add nsw i32 %97, 1
  store i32 %98, i32* %6, align 4
  br label %61, !llvm.loop !15

99:                                               ; preds = %61
  store i32 0, i32* %10, align 4
  br label %100

100:                                              ; preds = %123, %99
  %101 = load i32, i32* %10, align 4
  %102 = load i32, i32* @counterTail, align 4
  %103 = icmp slt i32 %101, %102
  br i1 %103, label %104, label %126

104:                                              ; preds = %100
  %105 = load i32, i32* %10, align 4
  %106 = sext i32 %105 to i64
  %107 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %106
  %108 = getelementptr inbounds %struct.Snake, %struct.Snake* %107, i32 0, i32 0
  %109 = load i32, i32* %10, align 4
  %110 = sext i32 %109 to i64
  %111 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %110
  %112 = getelementptr inbounds %struct.Snake, %struct.Snake* %111, i32 0, i32 1
  %113 = load i32, i32* %10, align 4
  %114 = sext i32 %113 to i64
  %115 = getelementptr inbounds [256 x %struct.Snake], [256 x %struct.Snake]* @snake, i64 0, i64 %114
  %116 = getelementptr inbounds %struct.Snake, %struct.Snake* %115, i32 0, i32 3
  %117 = bitcast %struct.Vector2* %108 to <2 x float>*
  %118 = load <2 x float>, <2 x float>* %117, align 4
  %119 = bitcast %struct.Vector2* %112 to <2 x float>*
  %120 = load <2 x float>, <2 x float>* %119, align 4
  %121 = bitcast %struct.Color* %116 to i32*
  %122 = load i32, i32* %121, align 4
  call void @DrawRectangleV(<2 x float> %118, <2 x float> %120, i32 %122)
  br label %123

123:                                              ; preds = %104
  %124 = load i32, i32* %10, align 4
  %125 = add nsw i32 %124, 1
  store i32 %125, i32* %10, align 4
  br label %100, !llvm.loop !16

126:                                              ; preds = %100
  %127 = load <2 x float>, <2 x float>* bitcast (%struct.Food* @fruit to <2 x float>*), align 4
  %128 = load <2 x float>, <2 x float>* bitcast (%struct.Vector2* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 1) to <2 x float>*), align 4
  %129 = load i32, i32* bitcast (%struct.Color* getelementptr inbounds (%struct.Food, %struct.Food* @fruit, i32 0, i32 3) to i32*), align 1
  call void @DrawRectangleV(<2 x float> %127, <2 x float> %128, i32 %129)
  %130 = load i8, i8* @pause, align 1
  %131 = trunc i8 %130 to i1
  br i1 %131, label %132, label %142

132:                                              ; preds = %126
  %133 = call i32 @MeasureText(i8* noundef getelementptr inbounds ([12 x i8], [12 x i8]* @.str, i64 0, i64 0), i32 noundef 40)
  %134 = sdiv i32 %133, 2
  %135 = sub nsw i32 400, %134
  %136 = getelementptr inbounds %struct.Color, %struct.Color* %11, i32 0, i32 0
  store i8 -126, i8* %136, align 1
  %137 = getelementptr inbounds %struct.Color, %struct.Color* %11, i32 0, i32 1
  store i8 -126, i8* %137, align 1
  %138 = getelementptr inbounds %struct.Color, %struct.Color* %11, i32 0, i32 2
  store i8 -126, i8* %138, align 1
  %139 = getelementptr inbounds %struct.Color, %struct.Color* %11, i32 0, i32 3
  store i8 -1, i8* %139, align 1
  %140 = bitcast %struct.Color* %11 to i32*
  %141 = load i32, i32* %140, align 1
  call void @DrawText(i8* noundef getelementptr inbounds ([12 x i8], [12 x i8]* @.str, i64 0, i64 0), i32 noundef %135, i32 noundef 185, i32 noundef 40, i32 %141)
  br label %142

142:                                              ; preds = %132, %126
  br label %158

143:                                              ; preds = %0
  %144 = call i32 @GetScreenWidth()
  %145 = sdiv i32 %144, 2
  %146 = call i32 @MeasureText(i8* noundef getelementptr inbounds ([28 x i8], [28 x i8]* @.str.1, i64 0, i64 0), i32 noundef 20)
  %147 = sdiv i32 %146, 2
  %148 = sub nsw i32 %145, %147
  %149 = call i32 @GetScreenHeight()
  %150 = sdiv i32 %149, 2
  %151 = sub nsw i32 %150, 50
  %152 = getelementptr inbounds %struct.Color, %struct.Color* %12, i32 0, i32 0
  store i8 -126, i8* %152, align 1
  %153 = getelementptr inbounds %struct.Color, %struct.Color* %12, i32 0, i32 1
  store i8 -126, i8* %153, align 1
  %154 = getelementptr inbounds %struct.Color, %struct.Color* %12, i32 0, i32 2
  store i8 -126, i8* %154, align 1
  %155 = getelementptr inbounds %struct.Color, %struct.Color* %12, i32 0, i32 3
  store i8 -1, i8* %155, align 1
  %156 = bitcast %struct.Color* %12 to i32*
  %157 = load i32, i32* %156, align 1
  call void @DrawText(i8* noundef getelementptr inbounds ([28 x i8], [28 x i8]* @.str.1, i64 0, i64 0), i32 noundef %148, i32 noundef %151, i32 noundef 20, i32 %157)
  br label %158

158:                                              ; preds = %143, %142
  call void @EndDrawing()
  ret void
}

declare void @BeginDrawing() #2

declare void @ClearBackground(i32) #2

declare void @DrawLineV(<2 x float>, <2 x float>, i32) #2

declare void @DrawRectangleV(<2 x float>, <2 x float>, i32) #2

declare void @DrawText(i8* noundef, i32 noundef, i32 noundef, i32 noundef, i32) #2

declare i32 @MeasureText(i8* noundef, i32 noundef) #2

declare i32 @GetScreenWidth() #2

declare i32 @GetScreenHeight() #2

declare void @EndDrawing() #2

; Function Attrs: noinline nounwind optnone uwtable
define dso_local void @UnloadGame() #0 {
  ret void
}

; Function Attrs: noinline nounwind optnone uwtable
define dso_local void @UpdateDrawFrame() #0 {
  call void @UpdateGame()
  call void @DrawGame()
  ret void
}

attributes #0 = { noinline nounwind optnone uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #1 = { argmemonly nofree nounwind willreturn }
attributes #2 = { "frame-pointer"="all" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #3 = { noinline nounwind optnone uwtable "frame-pointer"="all" "min-legal-vector-width"="64" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }

!llvm.module.flags = !{!0, !1, !2, !3, !4}
!llvm.ident = !{!5}

!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 7, !"PIC Level", i32 2}
!2 = !{i32 7, !"PIE Level", i32 2}
!3 = !{i32 7, !"uwtable", i32 1}
!4 = !{i32 7, !"frame-pointer", i32 2}
!5 = !{!"Ubuntu clang version 14.0.0-1ubuntu1.1"}
!6 = distinct !{!6, !7}
!7 = !{!"llvm.loop.mustprogress"}
!8 = distinct !{!8, !7}
!9 = distinct !{!9, !7}
!10 = distinct !{!10, !7}
!11 = distinct !{!11, !7}
!12 = distinct !{!12, !7}
!13 = distinct !{!13, !7}
!14 = distinct !{!14, !7}
!15 = distinct !{!15, !7}
!16 = distinct !{!16, !7}
