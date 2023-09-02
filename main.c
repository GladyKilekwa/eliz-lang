#include <stdio.h>
#include <stdlib.h>

int main()
{
    int errcode = system("./app");
    printf("%d\n", WEXITSTATUS(errcode));
    return 0;
}