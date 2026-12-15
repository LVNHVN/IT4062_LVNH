#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <netinet/in.h>

#define MAX_CLIENTS 32
#define BUFFER_SIZE 1024

typedef struct
{
    char id[10];
    char name[50];
    int price;
    int stock;
} Product;

/*
 * Tra ve:
 *  0: tiep tuc ket noi
 *  1: dong ket noi (QUIT hoac loi gui)
 */
int handle_command(int client, char *line, int *logged_in, Product products[])
{
    char command[32], argument[32], quantity[32], extra[2];
    int count = sscanf(line, "%31s %31s %31s %1s",
                       command, argument, quantity, extra);

    if (count == 2 && strcmp(command, "LOGIN") == 0)
    {
        int valid = 0;

        for (int j = 1; j <= 32; j++)
        {
            char account[10];
            snprintf(account, sizeof(account), "user%02d", j);

            if (strcmp(argument, account) == 0)
            {
                valid = 1;
                break;
            }
        }

        if (valid)
        {
            *logged_in = 1;
            send(client, "200 OK\n", 7, 0);
        }
        else
        {
            send(client, "403 INVALID_ACCOUNT\n", 20, 0);
        }
    }
    else if (count == 1 && strcmp(command, "LIST") == 0)
    {
        if (!*logged_in)
        {
            send(client, "401 NOT_LOGGED_IN\n", 18, 0);
        }
        else
        {
            send(client, "200 OK\n", 7, 0);

            for (int j = 0; j < 3; j++)
            {
                char response[1024];
                int len = snprintf(response, sizeof(response),
                                   "%s|%s|%d|%d\n",
                                   products[j].id, products[j].name,
                                   products[j].price, products[j].stock);
                send(client, response, len, 0);
            }

            send(client, "END\n", 4, 0);
        }
    }
    else if (count == 3 && strcmp(command, "ORDER") == 0)
    {
        if (!*logged_in)
        {
            send(client, "401 NOT_LOGGED_IN\n", 18, 0);
        }
        else
        {
            int product_index = -1;

            for (int j = 0; j < 3; j++)
            {
                if (strcmp(argument, products[j].id) == 0)
                {
                    product_index = j;
                    break;
                }
            }

            if (product_index == -1)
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
                else if (amount > products[product_index].stock)
                {
                    send(client, "409 INSUFFICIENT_STOCK\n", 23, 0);
                }
                else
                {
                    products[product_index].stock -= amount;
                    int total = products[product_index].price * amount;

                    char response[100];
                    int len = snprintf(response, sizeof(response),
                                       "200 OK %d\n", total);
                    send(client, response, len, 0);
                }
            }
        }
    }
    else if (count == 1 && strcmp(command, "QUIT") == 0)
    {
        send(client, "200 OK\n", 7, 0);
        return 1;
    }
    else
    {
        send(client, "400 BAD_REQUEST\n", 16, 0);
    }

    return 0;
}

int main(int argc, char *argv[])
{
    Product products[] = {
        {"P01", "Mouse", 100000, 10},
        {"P02", "Keyboard", 200000, 20},
        {"P03", "Monitor", 2000000, 5}
    };

    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1)
    {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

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

    int clients[MAX_CLIENTS];
    int logged_in[MAX_CLIENTS] = {0};

    char input[MAX_CLIENTS][BUFFER_SIZE];
    int input_len[MAX_CLIENTS] = {0};
    int too_long[MAX_CLIENTS] = {0};

    for (int i = 0; i < MAX_CLIENTS; i++)
        clients[i] = -1;

    printf("Server is listening on port %s\n", argv[1]);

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
                    max_fd = clients[i];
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
                    input_len[i] = 0;
                    too_long[i] = 0;

                    send(client, "200 OK\n", 7, 0);
                    printf("Client %d connected, slot %d\n", client, i);
                }
            }
        }

        for (int i = 0; i < MAX_CLIENTS; i++)
        {
            int client = clients[i];

            if (client == -1 || !FD_ISSET(client, &read_fds))
                continue;

            char buffer[BUFFER_SIZE];
            int n = recv(client, buffer, sizeof(buffer), 0);

            if (n <= 0)
            {
                printf("Client %d disconnected\n", client);
                close(client);
                clients[i] = -1;
                continue;
            }

            for (int j = 0; j < n; j++)
            {
                char c = buffer[j];

                if (c == '\n')
                {
                    if (too_long[i])
                    {
                        send(client, "400 BAD_REQUEST\n", 16, 0);
                    }
                    else
                    {
                        input[i][input_len[i]] = '\0';

                        int should_close = handle_command(
                            client, input[i], &logged_in[i], products
                        );

                        if (should_close)
                        {
                            close(client);
                            clients[i] = -1;
                            break;
                        }
                    }

                    input_len[i] = 0;
                    too_long[i] = 0;
                }
                else if (!too_long[i])
                {
                    if (input_len[i] < BUFFER_SIZE - 1)
                    {
                        input[i][input_len[i]] = c;
                        input_len[i]++;
                    }
                    else
                    {
                        too_long[i] = 1;
                    }
                }
            }
        }
    }

    close(listener);
    return 0;
}