#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <dirent.h>

static void send_all(int client_socket, const char *message)
{
    size_t total = strlen(message);
    size_t sent = 0;

    while (sent < total)
    {
        ssize_t n = send(client_socket, message + sent, total - sent, 0);
        if (n <= 0)
        {
            break;
        }
        sent += (size_t)n;
    }
}

static void handle_ls(int client_socket)
{
    DIR *dir = opendir(".");
    if (dir == NULL)
    {
        send_all(client_socket, "Cannot open current directory\n");
        return;
    }
    struct dirent *entry;
    int empty = 1;

    while ((entry = readdir(dir)) != NULL)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }

        empty = 0;

        send_all(client_socket, entry->d_name);
        send_all(client_socket, "\n");
    }

    closedir(dir);

    if (empty)
    {
        send_all(client_socket, "(empty directory)\n");
    }
}

static void handle_ifconfig(int client_socket)
{
    FILE *fp = popen("ifconfig", "r");
    if (fp == NULL)
    {
        send_all(client_socket, "Cannot execute ifconfig\n");
        return;
    }

    char buffer[4096];
    while (fgets(buffer, sizeof(buffer), fp) != NULL)
    {
        send_all(client_socket, buffer);
    }

    pclose(fp);
}

int main()
{
    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1)
    {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8081);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) == -1)
    {
        perror("bind");
        close(listener);
        exit(EXIT_FAILURE);
    }

    if (listen(listener, 5) == -1)
    {
        perror("listen");
        close(listener);
        exit(EXIT_FAILURE);
    }

    printf("Server is listening on port 8081...\n");

    while (1)
    {
        int client_socket = accept(listener, NULL, NULL);
        if (client_socket == -1)
        {
            perror("accept");
            continue;
        }

        printf("Client connected!\n");

        while (1)
        {
            char buffer[1024];
            ssize_t bytes_received = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
            if (bytes_received <= 0)
            {
                close(client_socket);
                continue;
            }

            buffer[bytes_received] = '\0';
            buffer[strcspn(buffer, "\r\n")] = '\0';
            printf("Received command: %s\n", buffer);

            if (strcmp(buffer, "ls") == 0)
            {
                handle_ls(client_socket);
            }
            else if (strcmp(buffer, "ifconfig") == 0)
            {
                handle_ifconfig(client_socket);
            }
            else
            {
                send_all(client_socket, "Invalid command\n");
            }
        }
        close(client_socket);
    }

    close(listener);
    return 0;
}
