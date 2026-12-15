#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/ioctl.h>

#define MAX_CLIENTS 10
#define BUF_SIZE 1024

int io_mode = 1;

// Remove client at index `idx` from client_sockets, shifting the
// remaining elements left so the array stays contiguous, then
// decrement num_clients.
void remove_client(int client_sockets[], int *num_clients, int idx) {
    for (int i = idx; i < *num_clients - 1; i++) {
        client_sockets[i] = client_sockets[i + 1];
    }
    client_sockets[*num_clients - 1] = 0;
    (*num_clients)--;
}

// Send `message` to every connected client except `sender`.
void broadcast_message(int client_sockets[], int num_clients, int sender,
                        const char *message, int length) {
    for (int i = 0; i < num_clients; i++) {
        if (client_sockets[i] != sender) {
            send(client_sockets[i], message, length, 0);
        }
    }
}

int main() {
    int listener = socket(
        AF_INET,
        SOCK_STREAM,
        IPPROTO_TCP
    );

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = INADDR_ANY;

    int opt = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    if (bind(
            listener,
            (struct sockaddr *)&addr,
            sizeof(addr)
        ) == -1
    ) {
        perror("bind() failed");
        return 1;
    }

    if (listen(listener, 5) == -1) {
        perror("listen() failed");
        return 1;
    }

    char buffer[BUF_SIZE] = {0};
    int client_sockets[MAX_CLIENTS] = {0};
    int num_clients = 0;

    ioctl(listener, FIONBIO, &io_mode);

    printf("Chat room server listening on port 8080...\n");

    while (1) {
        int client = accept(
            listener,
            NULL,
            NULL
        );

        if (client == -1) {
            // No new client, continue to check existing clients
        } else {
            if (num_clients < MAX_CLIENTS) {
                client_sockets[num_clients++] = client;
                ioctl(client, FIONBIO, &io_mode);
                printf("New client connected: %d (total: %d)\n", client, num_clients);
            } else {
                printf("Max clients reached. Rejecting new connection.\n");
                close(client);
            }
        }

        for (int i = 0; i < num_clients; i++) {
            memset(buffer, 0, sizeof(buffer));
            int byte_received = recv(
                client_sockets[i],
                buffer,
                sizeof(buffer) - 1,
                0
            );

            if (byte_received > 0) {
                buffer[byte_received] = '\0';
                printf("Received %d bytes from client %d: %s\n",
                       byte_received, client_sockets[i], buffer);

                // Broadcast the message to every other connected client.
                broadcast_message(client_sockets, num_clients, client_sockets[i],
                                   buffer, byte_received);
            } else if (byte_received == 0) {
                // Client closed the connection: close the socket and
                // immediately remove it from the array, shifting the
                // remaining clients left so the array stays contiguous.
                printf("Client %d disconnected.\n", client_sockets[i]);
                close(client_sockets[i]);
                remove_client(client_sockets, &num_clients, i);
                i--; // Re-check the element that shifted into this index
            } else {
                continue; // No data received, continue to next client
            }
        }
    }

    close(listener);
    return 0;
}
