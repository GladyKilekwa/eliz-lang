#include "raylib.h"
#include "rlgl.h"
#include "raymath.h"
#include <stdlib.h>
#include <stdio.h>

typedef enum Direction {
    DIR_UP,
    DIR_DOWN,
    DIR_RIGHT,
    DIR_LEFT
} Direction;

int main()
{
    const int WIN_HEIGHT = 500;
    const int WIN_WIDTH  = 500;

    bool gameover = false;

    Direction snake_d = DIR_RIGHT;
    int snake_x = 1;
    int snake_y = 1;
    int snake_size = 20;
    int speed = 1;

    int fruit_x = GetRandomValue(0, WIN_WIDTH);
    int fruit_y = GetRandomValue(0, WIN_HEIGHT);
    
    InitWindow(WIN_WIDTH, WIN_HEIGHT, "Snake");
    SetTargetFPS(300);

    while(!WindowShouldClose())
    {
        BeginDrawing();
        ClearBackground(BLACK);

        if(IsKeyPressed(KEY_UP))
        {
            snake_d = DIR_UP;
        } else if (IsKeyPressed(KEY_DOWN))
        {
            snake_d = DIR_DOWN;
        } else if (IsKeyDown(KEY_RIGHT))
        {
            snake_d = DIR_RIGHT;
        } else if(IsKeyDown(KEY_LEFT)) {
            snake_d = DIR_LEFT;
        }

        switch (snake_d)
        {
        case DIR_RIGHT:
            if(snake_x < WIN_WIDTH-snake_size)
                snake_x += speed;
            else gameover = true;
            break;
        case DIR_LEFT:
            if(snake_x > 0)
            snake_x -= speed;
            else gameover = true;
            break;
        case DIR_UP:
            if(snake_y > 0)
            snake_y -= speed;
            else gameover = true;
            break;
        case DIR_DOWN:
            if(snake_y < WIN_HEIGHT-snake_size)
            snake_y += speed;
            else gameover = true;
            break;
        default:
            break;
        }

        if(snake_x == fruit_x-20 && snake_y == fruit_y-20)
        {
            fruit_x = GetRandomValue(0, WIN_WIDTH);
            fruit_y = GetRandomValue(0, WIN_HEIGHT);
        }
        DrawRectangle(snake_x, snake_y, snake_size, snake_size, BLUE);
        DrawRectangle(fruit_x, fruit_y, 20, 20, RED);

        if(gameover)
        {
            DrawText("GAME OVER", (int)WIN_WIDTH/4-50, (int)WIN_HEIGHT/2, 50, YELLOW);
            // break;
        }
    
        EndDrawing();
    }

    CloseWindow();

    return 0;
}