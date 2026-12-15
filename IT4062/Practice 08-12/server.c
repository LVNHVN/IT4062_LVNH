#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>

typedef struct
{
    int id;
    char username[10];
    char password[10];
    int status;
    int slot;
} Users;
Users users[3] = {
    {1, "user01", "123456", 0, 0},
    {2, "user02", "123456", 0, 0},
    {3, "user03", "123456", 0, 0}
};

int main(int argc, char *argv[])
{
    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1)
    {
        perror("socket");
        return 1;
    }

    int opt = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1)
    {
        perror("setsockopt");
        close(listener);
        return 1;
    }

    struct sockaddr_in server_addr = {0};
    server_addr.sin_family = AF_INET;
    // server_addr.sin_port = htons(atoi(argv[1]));
    server_addr.sin_port = htons(8080);
    server_addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(listener, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1 ||
        listen(listener, 5) == -1)
    {
        perror("bind or listen");
        close(listener);
        return 1;
    }

    // printf("Server is listening on port %s\n", argv[1]);
    printf("Server is listening on port 8080\n");

    int clients[32];
    int logged_in[32];
    int parked[20];
    for(int i = 0; i < 32; i++)
        clients[i] = -1;
    for(int i = 0; i < 32; i++)
        logged_in[i] = -1;
    for(int i = 0; i < 20; i++)
        parked[i] = -1;

    while (1)
    {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(listener, &read_fds);
        int max_fd = listener;
        for (int i = 0; i < 32; i++)
        {
            if (clients[i] != -1)
            {
                FD_SET(clients[i], &read_fds);
                if (clients[i] > max_fd)
                {
                    max_fd = clients[i];
                }
            }
        }

        if (select(max_fd + 1, &read_fds, NULL, NULL, NULL) == -1)
        {
            if (errno == EINTR)
                continue;
            perror("select");
            break;
        }
        if (FD_ISSET(listener, &read_fds))
        {
            int client = accept(listener, NULL, NULL);
            if (client == -1)
            {
                perror("accept");
            }
            else
            {
                int i;
                for (i = 0; i < 32 && clients[i] != -1; i++)
                {}
                if (i == 32 || client >= FD_SETSIZE)
                {
                    send(client, "500 SERVER_ERROR\n", 17, 0);
                    close(client);
                }
                else
                {
                    clients[i] = client;
                    send(client, "200 OK\n", 7, 0);
                    printf("Client %d connected, slot %d\n", client, i);
                }
            }
        }
        for (int i = 0; i < 32; i++)
        {
            int client = clients[i];
            if (client == -1)
                continue;
            if (FD_ISSET(client, &read_fds))
            {
                char buffer[1024];
                int bytes_received = recv(client, buffer, sizeof(buffer) - 1, 0);
                if (bytes_received <= 0)
                {
                    printf("Client %d disconnected, slot %d\n", client, i);
                    close(client);
                    clients[i] = -1;
                }
                else
                {
                    buffer[bytes_received] = '\0';
                    printf("Received from client %d: %s", client, buffer);
                    char command[32], arg1[32], arg2[32], extra[2];
                    int count = sscanf(buffer, "%31s %31s %31s %1s", command, arg1, arg2, extra);
                    int userid = 0;
                    if (count == 3 && strcmp(command, "LOGIN") == 0)
                    {
                        int valid = 0;
                        for (int j = 0; j < 3; j++)
                        {
                            if (strcmp(arg1, users[j].username) == 0 && strcmp(arg2, users[j].password) == 0)
                            {
                                if (users[j].status == 1)
                                {
                                    break;
                                }
                                users[j].status = 1;
                                logged_in[i] = 1;
                                valid = 1;
                                userid = j;
                                break;
                            }
                        }
                        if (valid == 0)
                        {
                            send(client, "401 UNAUTHORIZED\n", 17, 0);
                        }
                        else
                        {
                            send(client, "200 OK\n", 7, 0);
                        }
                    }
                    else if (count == 1 && strcmp(command, "LIST") == 0)
                    {
                        if (logged_in[i] == -1)
                        {
                            send(client, "401 UNAUTHORIZED\n", 17, 0);
                        }
                        else
                        {
                            send(client, "200 OK\n", 7, 0);
                            for (int i = 0; i < 20; i++)
                            {
                                char id[32] = "";
                                char respone[32] = "";
                                snprintf(id, sizeof(id), "%d", i + 1);
                                send(client, id, strlen(id), 0);
                                if (parked[i] == 1)
                                {
                                    strcat(respone, ":OCCUPIED\n");
                                    send(client, respone, strlen(respone), 0);
                                }
                                else
                                {
                                    strcat(respone, ":FREE\n");
                                    send(client, respone, strlen(respone), 0);
                                }
                            }
                        }
                    }
                    else if (count == 2 && strcmp(command, "PARK") == 0)
                    {
                        int id = atoi(arg1);
                        if (parked[id - 1] == 1)
                        {
                            send(client, "409 CONFLICT SLOT_OCCUPIED\n", 27, 0);
                        }
                        else
                        {
                            char id_str[32] = "";
                            snprintf(id_str, sizeof(id_str), "%d\n", id);
                            send(client, "200 OK ", 7, 0);
                            send(client, id_str, strlen(id_str), 0);
                            parked[users[userid].slot - 1] = -1;
                            parked[id - 1] = 1;
                            users[userid].slot = id;
                        }
                    }
                    else if (count == 2 && strcmp(command, "LEAVE") == 0)
                    {
                        int id = atoi(arg1);
                        if (parked[id - 1] == -1 || users[userid].slot != id)
                        {
                            send(client, "409 CONFLICT WRONG_SLOT\n", 24, 0);
                        }
                        else
                        {
                            char id_str[32] = "";
                            snprintf(id_str, sizeof(id_str), "%d\n", id);
                            send(client, "200 OK ", 7, 0);
                            send(client, id_str, strlen(id_str), 0);
                            parked[users[userid].slot - 1] = -1;
                            users[userid].slot = 0;
                        }
                    }
                    else if (count == 1 && strcmp(command, "MY_SLOT") == 0)
                    {
                        int id = users[userid].slot;
                        char id_str[32] = "";
                        snprintf(id_str, sizeof(id_str), "%d\n", id);
                        send(client, "200 OK ", 7, 0);
                        send(client, id_str, strlen(id_str), 0);
                    }
                    else if (count == 1 && strcmp(command, "QUIT") == 0)
                    {
                        send(client, "200 OK\n", 7, 0);
                        close(client);
                        clients[i] = -1;
                        logged_in[i] = -1;
                        parked[users[userid].slot - 1] = -1;
                        users[userid].status = 0;
                        users[userid].slot = 0;
                    }
                    else
                    {
                        send(client, "400 BAD_REQUEST\n", 16, 0);
                    }
                }
            }
        }
    }
}