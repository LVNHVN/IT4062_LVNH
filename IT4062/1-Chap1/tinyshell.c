#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

static void cmd_cd(char *arg)
{
    if (arg == NULL || arg[0] == '\0')
    {
        fprintf(stderr, "cd: missing argument\n");
        return;
    }
    if (chdir(arg) != 0)
    {
        fprintf(stderr, "cd: %s: %s\n", arg, strerror(errno));
    }
}

static void cmd_pwd(void)
{
    char cwd[1024];
    if (getcwd(cwd, sizeof cwd) != NULL)
    {
        printf("%s\n", cwd);
    }
    else
    {
        fprintf(stderr, "pwd: %s\n", strerror(errno));
    }
}

static void cmd_cat(char *arg)
{
    if (arg == NULL || arg[0] == '\0')
    {
        fprintf(stderr, "cat: missing argument\n");
        return;
    }
    FILE *f = fopen(arg, "rt");
    if (f == NULL)
    {
        fprintf(stderr, "cat: %s: %s\n", arg, strerror(errno));
        return;
    }
    char line[1024];
    while (fgets(line, sizeof line, f) != NULL)
    {
        fputs(line, stdout);
    }
    fclose(f);
}

int main()
{
    char line[1024];

    while (1)
    {
        printf("tinyshell> ");
        fflush(stdout);
        if (fgets(line, sizeof line, stdin) == NULL)
        {
            break;
        }
        line[strcspn(line, "\r\n")] = '\0';
        char *cmd = strtok(line, " \t");
        if (cmd == NULL)
        {
            continue;
        }
        char *arg = strtok(NULL, "");
        if (arg != NULL)
        {
            while (*arg == ' ' || *arg == '\t')
            {
                arg++;
            }
        }
        if (strcmp(cmd, "exit") == 0)
        {
            break;
        }
        else if (strcmp(cmd, "cd") == 0)
        {
            cmd_cd(arg);
        }
        else if (strcmp(cmd, "pwd") == 0)
        {
            cmd_pwd();
        }
        else if (strcmp(cmd, "cat") == 0)
        {
            cmd_cat(arg);
        }
        else
        {
            fprintf(stderr, "%s: command not found\n", cmd);
        }
    }
    return 0;
}
