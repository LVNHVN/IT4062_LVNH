#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

void print_file_name(char *name)
{
    struct dirent **namelist;
    int n = scandir(".", &namelist, NULL, NULL);
    for (int i = 0; i < n; i++)
    {
        char *filename = namelist[i]->d_name;
        if (strcmp(filename, ".") == 0 || strcmp(filename, "..") == 0)
        {
            free(namelist[i]);
            continue;
        }
        struct stat st;
        if (stat(filename, &st) == 0)
        {
            if (S_ISDIR(st.st_mode))
            {
                printf("<a href=\"%s\"><b>%s</b></a><br>\n",
                       filename, filename);
            }
            else
            {
                printf("<a href=\"%s\"><i>%s</i></a><br>\n",
                       filename, filename);
            }
        }
        free(namelist[i]);
    }
    free(namelist);
}

static int is_directory(const char *name)
{
    struct stat st;
    if (stat(name, &st) == 0)
    {
        return S_ISDIR(st.st_mode);
    }
    return 0;
}

int main()
{
    system("ifconfig > ip.txt");
    FILE *ipfile = fopen("ip.txt", "rt");
    while (!feof(ipfile))
    {
        char line[1024];
        fgets(line, sizeof(line), ipfile);
        printf("%s", line);
    }
    fclose(ipfile);
    system("ls -a -l > ls.txt");
    FILE *lsfile = fopen("ls.txt", "rt");
    while (!feof(lsfile))
    {
        char line[1024];
        fgets(line, sizeof(line), lsfile);
        if (line[0] == 'd')
        {
            continue;
        }
        if (line[0] == '-')
        {
            char permissions[256], id[256], owner[256], group[256], size[256], month[256], date[256], time[256], filename[256];
            sscanf(line, "%s%s%s%s%s%s%s%s%s", permissions, id, owner, group, size, month, date, time, filename);
            printf("%s: %s\n", filename, size);
        }
    }
    fclose(lsfile);
    printf("\n");
    print_file_name(".");
    char input[256];
    while (scanf("%s", input) != EOF)
    {
        if (strcmp(input, "..") == 0)
        {
            char cwd[1024];
            getcwd(cwd, sizeof cwd);
            if (strcmp(cwd, "/") == 0)
            {
                printf("This current folder is the root\n");
            }
            else
            {
                chdir("..");
                print_file_name(".");
            }
        }
        else if (is_directory(input))
        {
            chdir(input);
            print_file_name(".");
        }
        else
        {
            printf("'%s' is not a directory\n", input);
        }
    }
    return 0;
}