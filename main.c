typedef struct Result {
    char code;
    char *message;
    char *source;
} Result;

Result *ResultGet(char code, char *message, char *source)
{
    Result res = {
        code, message, source
    };
    return &res;
}

int main()
{
    int res; 
    ResultGet(0, "Exit success", "main");
}