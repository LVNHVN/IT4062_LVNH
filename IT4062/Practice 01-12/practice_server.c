#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>

#define MAX_CLIENTS 32

typedef struct
{
    char id[10];
    char name[50];
    int price;
    int stock;
} Product;

// argc: so luong tham so truyen vao
// argv: mang chua cac tham so truyen vao
// argc = 2, argv[0] = program name, argv[1] = port number
int main(int argc, char *argv[])
{
    Product products[] = {
        {"P01", "Mouse", 100000, 10},
        {"P02", "Keyboard", 200000, 20},
        {"P03", "Monitor", 2000000, 5}};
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
    server_addr.sin_port = htons(atoi(argv[1]));
    server_addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(listener, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1 ||
        listen(listener, 5) == -1)
    {
        perror("bind or listen");
        close(listener);
        return 1;
    }

    printf("Server is listening on port %s\n", argv[1]);
    // Ket noi voi 1 client
    /*int client = accept(listener, NULL, NULL);
    printf("Client connected\n");
    send(client, "200 OK\n", 7, 0);
    close(client);
    close(listener);
    return 0; */
    // Ket noi voi n client
    int clients[MAX_CLIENTS];
    // client[i] = -1 : chua co ket noi voi client nao ca
    // client[i] >= 0 : da co ket noi voi client thu i
    // client[i] = socket descriptor cua client thu i
    int logged_in[MAX_CLIENTS] = {0};
    // logged_in[i] = 0 : client thu i chua dang nhap
    // logged_in[i] = 1 : client thu i da dang nhap
    for (int i = 0; i < MAX_CLIENTS; i++)
    {
        clients[i] = -1;
    }
    while (1)
    {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(listener, &read_fds);
        int max_fd = listener;
        for (int i = 0; i < MAX_CLIENTS; i++)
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
        // Nhan ket noi moi tu client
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
                for (i = 0; i < MAX_CLIENTS && clients[i] != -1; i++)
                    ;
                if (i == MAX_CLIENTS || client >= FD_SETSIZE)
                {
                    send(client, "503 SERVER_BUSY\n", 16, 0);
                    close(client);
                }
                else
                {
                    clients[i] = client;
                    logged_in[i] = 0;
                    send(client, "200 OK\n", 7, 0);
                    printf("Client %d connected, slot %d\n", client, i);
                }
            }
        }
        // Nhan du lieu tu client hoac phat hien dong ket noi
        for (int i = 0; i < MAX_CLIENTS; i++)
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
                    char command[32], username_or_product_id[32], quantity[32], extra[2];
                    int count = sscanf(buffer, "%31s %31s %31s %1s", command, username_or_product_id, quantity, extra);
                    if (count == 2 && strcmp(command, "LOGIN") == 0)
                    {
                        int valid = 0;
                        for (int j = 1; j <= 32; j++)
                        {
                            char account[10];
                            snprintf(account, sizeof(account), "user%02d", j);
                            if (strcmp(username_or_product_id, account) == 0)
                            {
                                logged_in[i] = 1;
                                valid = 1;
                                break;
                            }
                        }
                        if (!valid)
                        {
                            send(client, "403 INVALID_ACCOUNT\n", 20, 0);
                        }
                        else
                        {
                            send(client, "200 OK\n", 7, 0);
                        }
                    }
                    else if (count == 1 && strcmp(command, "LIST") == 0)
                    {
                        if (!logged_in[i])
                        {
                            send(client, "401 NOT_LOGGED_IN\n", 18, 0);
                        }
                        else
                        {
                            send(client, "200 OK\n", 7, 0);
                            for (int j = 0; j < 3; j++)
                            {
                                char response[1024];
                                int len = snprintf(response, sizeof(response), "%s|%s|%d|%d\n", products[j].id, products[j].name, products[j].price, products[j].stock);
                                send(client, response, len, 0);
                            }
                            send(client, "END\n", 4, 0);
                        }
                    }
                    else if (count == 3 && strcmp(command, "ORDER") == 0)
                    {
                        if (!logged_in[i])
                        {
                            send(client, "401 NOT_LOGGED_IN\n", 18, 0);
                        }
                        else
                        {
                            int found = 0;
                            for (int j = 0; j < 3; j++)
                            {
                                if (strcmp(username_or_product_id, products[j].id) == 0)
                                {
                                    found = 1;
                                    break;
                                }
                            }
                            if (found == 0)
                            {
                                send(client, "404 PRODUCT_NOT_FOUND\n", 22, 0);
                            }
                            else
                            {
                                int amount = atoi(quantity);
                                if (amount <= 0)
                                {
                                    send(client, "400 BAD_REQUEST\n", 16, 0);
                                }
                                else
                                {
                                    for (int j = 0; j < 3; j++)
                                    {
                                        if (strcmp(username_or_product_id, products[j].id) == 0)
                                        {
                                            if (amount > products[j].stock)
                                            {
                                                send(client, "409 INSUFFICIENT_STOCK\n", 23, 0);
                                            }
                                            else
                                            {
                                                products[j].stock -= amount;
                                                int total = products[j].price * amount;
                                                char response[1024];
                                                int len = snprintf(response, sizeof(response), "200 OK %d\n", total);
                                                send(client, response, len, 0);
                                            }
                                            break;
                                        }
                                    }
                                }
                            }
                        }
                    }
                    else if (count == 1 && strcmp(command, "QUIT") == 0)
                    {
                        send(client, "200 OK\n", 7, 0);
                        close(client);
                        clients[i] = -1;
                    }
                    else
                    {
                        send(client, "400 BAD_REQUEST\n", 16, 0);
                    }
                }
            }
        }
    }
    return 0;
}