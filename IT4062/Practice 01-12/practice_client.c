#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netdb.h>
#include <string.h>
#include <errno.h>
#include <arpa/inet.h>

int read_line(int sock, char *buffer, int size)
{
    int i = 0;
    while (i < size - 1)
    {
        int n = recv(sock, &buffer[i], 1, 0);
        if (n <= 0)
            return -1;
        if (buffer[i++] == '\n')
        {
            buffer[i] = '\0';
            return i;
        }
    }
    printf("Dong phan hoi qua dai\n");
    return -1;
}

// argc: so luong tham so truyen vao
// argv: mang chua cac tham so truyen vao
// argc = 3, argv[0] = program name, argv[1] = server IP address, argv[2] = port number
int main(int argc, char *argv[])
{
    // Tạo Socket TCP
    int client_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    // Tạo địa chỉ và cổng của server mà client muốn kết nối
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[2]));
    addr.sin_addr.s_addr = inet_addr(argv[1]);

    // Kết nối đến server
    int res = connect(client_socket, (struct sockaddr *)&addr, sizeof(addr));
    if (res == -1)
    {
        perror("connect");
        close(client_socket);
        exit(EXIT_FAILURE);
    }

    /*char buffer[1024];
    int n = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
    if (n > 0)
    {
        buffer[n] = '\0';
        printf("Received: %s\n", buffer);
    }
    while (1)
    {
        if (fgets(buffer, sizeof(buffer), stdin) == NULL)
            break;
        send(client_socket, buffer, strlen(buffer), 0);
        int n = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        if (n <= 0)
            break;
        buffer[n] = '\0';
        printf("Received: %s\n", buffer);
    } */
    char buffer[1024];
    if (read_line(client_socket, buffer, sizeof(buffer)) <= 0)
    {
        close(client_socket);
        return 0;
    }
    printf("Received: %s\n", buffer);
    if (strcmp(buffer, "200 OK\n") != 0)
    {
        close(client_socket);
        return 0;
    }
    while (1)
    {
        if (fgets(buffer, sizeof(buffer), stdin) == NULL)
            break;
        char command[32] = "";
        int is_list = sscanf(buffer, "%31s", command) == 1 && strcmp(command, "LIST") == 0;
        send(client_socket, buffer, strlen(buffer), 0);
        if (read_line(client_socket, buffer, sizeof(buffer)) < 0)
            break;
        printf("%s", buffer);
        if (is_list && strcmp(buffer, "200 OK\n") == 0)
        {
            do
            {
                if (read_line(client_socket, buffer, sizeof(buffer)) < 0)
                {
                    close(client_socket);
                    return 0;
                }
                printf("%s", buffer);
            } while (strcmp(buffer, "END\n") != 0);
        }
        if (strcmp(command, "QUIT") == 0 && strcmp(buffer, "200 OK\n") == 0)
            break;
    }
    close(client_socket);
    return 0;
}