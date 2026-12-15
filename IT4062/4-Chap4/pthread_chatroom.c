#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <errno.h>

#define MAX_LINE 1024

typedef struct client_list {
    int client;
    char nickname[50];
    struct client_list *next;
} client_list;

client_list *client_head = NULL, *owner = NULL;
char topic[MAX_LINE + 1] = "", topic_author[50] = "";
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

int send_text(int client, const char *text)
{
    size_t remaining = strlen(text);
    while (remaining > 0) {
        ssize_t n = send(client, text, remaining, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            shutdown(client, SHUT_RDWR);
            return -1;
        }
        text += n;
        remaining -= (size_t)n;
    }
    return 0;
}

void reply(int client, int code)
{
    const char *text;
    switch (code) {
        case 100: text = "100 OK\r\n"; break;
        case 200: text = "200 NICKNAME IN USE\r\n"; break;
        case 201: text = "201 INVALID NICK NAME\r\n"; break;
        case 202: text = "202 UNKNOWN NICKNAME\r\n"; break;
        case 203: text = "203 DENIED\r\n"; break;
        default: text = "999 UNKNOWN ERROR\r\n"; break;
    }
    send_text(client, text);
}

int broadcast(const char *text, client_list *except)
{
    int result = 0;
    for (client_list *p = client_head; p != NULL; p = p->next) {
        if (p != except && p->nickname[0] != '\0' && send_text(p->client, text) != 0)
            result = -1;
    }
    return result;
}

client_list *find_client(const char *nickname)
{
    for (client_list *p = client_head; p != NULL; p = p->next) {
        if (p->nickname[0] != '\0' && strcmp(p->nickname, nickname) == 0)
            return p;
    }
    return NULL;
}

int valid_nickname(const char *nickname)
{
    size_t length = strlen(nickname);
    if (length == 0 || length >= 50) return 0;
    for (size_t i = 0; i < length; i++) {
        char c = nickname[i];
        if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9')) return 0;
    }
    return 1;
}

void leave_room(client_list *client)
{
    client->nickname[0] = '\0';
    if (owner != client) return;
    owner = NULL;
    for (client_list *p = client_head; p != NULL; p = p->next) {
        if (p->nickname[0] != '\0') {
            owner = p;
            break;
        }
    }
    if (owner != NULL) {
        char message[64];
        snprintf(message, sizeof(message), "OP %s\r\n", owner->nickname);
        broadcast(message, NULL);
    } else {
        topic[0] = topic_author[0] = '\0';
    }
}

void process_command(client_list *client, char *command)
{
    char *argument = strchr(command, ' ');
    if (argument != NULL) {
        *argument++ = '\0';
        while (*argument == ' ') argument++;
    } else {
        argument = command + strlen(command);
    }
    char message[MAX_LINE + 128];

    if (strcmp(command, "JOIN") == 0) {
        if (client->nickname[0] != '\0') {
            reply(client->client, 999);
        } else if (!valid_nickname(argument)) {
            reply(client->client, 201);
        } else if (find_client(argument) != NULL) {
            reply(client->client, 200);
        } else {
            strcpy(client->nickname, argument);
            if (owner == NULL) owner = client;
            reply(client->client, 100);
            if (topic[0] != '\0') {
                snprintf(message, sizeof(message), "TOPIC %s %s\r\n", topic_author, topic);
                send_text(client->client, message);
            }
            for (client_list *p = client_head; p != NULL; p = p->next) {
                if (p != client && p->nickname[0] != '\0') {
                    snprintf(message, sizeof(message), "JOIN %s\r\n", p->nickname);
                    send_text(client->client, message);
                }
            }
            snprintf(message, sizeof(message), "OP %s\r\n", owner->nickname);
            send_text(client->client, message);
            snprintf(message, sizeof(message), "JOIN %s\r\n", client->nickname);
            broadcast(message, client);
        }
        return;
    }

    if ((strcmp(command, "OP") == 0 || strcmp(command, "KICK") == 0 ||
         strcmp(command, "TOPIC") == 0) && client != owner) {
        reply(client->client, 203);
        return;
    }
    if (client->nickname[0] == '\0') {
        reply(client->client, 999);
        return;
    }

    if (strcmp(command, "MSG") == 0 && argument[0] != '\0') {
        snprintf(message, sizeof(message), "MSG %s %s\r\n", client->nickname, argument);
        reply(client->client, broadcast(message, client) == 0 ? 100 : 999);
    } else if (strcmp(command, "PMSG") == 0) {
        char *body = strchr(argument, ' ');
        if (body == NULL) {
            reply(client->client, 999);
            return;
        }
        *body++ = '\0';
        while (*body == ' ') body++;
        client_list *recipient = find_client(argument);
        if (argument[0] == '\0' || body[0] == '\0') {
            reply(client->client, 999);
        } else if (recipient == NULL) {
            reply(client->client, 202);
        } else {
            snprintf(message, sizeof(message), "PMSG %s %s\r\n", client->nickname, body);
            reply(client->client, send_text(recipient->client, message) == 0 ? 100 : 999);
        }
    } else if (strcmp(command, "OP") == 0 || strcmp(command, "KICK") == 0) {
        client_list *target = find_client(argument);
        if (argument[0] == '\0' || strchr(argument, ' ') != NULL) {
            reply(client->client, 999);
        } else if (target == NULL) {
            reply(client->client, 202);
        } else {
            reply(client->client, 100);
            if (strcmp(command, "OP") == 0) {
                owner = target;
                snprintf(message, sizeof(message), "OP %s\r\n", target->nickname);
                broadcast(message, NULL);
            } else {
                snprintf(message, sizeof(message), "KICK %s %s\r\n",
                         target->nickname, client->nickname);
                broadcast(message, NULL);
                leave_room(target);
            }
        }
    } else if (strcmp(command, "TOPIC") == 0 && argument[0] != '\0') {
        strcpy(topic, argument);
        strcpy(topic_author, client->nickname);
        snprintf(message, sizeof(message), "TOPIC %s %s\r\n", topic_author, topic);
        reply(client->client, 100);
        broadcast(message, NULL);
    } else if (strcmp(command, "QUIT") == 0 && argument[0] == '\0') {
        snprintf(message, sizeof(message), "QUIT %s\r\n", client->nickname);
        reply(client->client, 100);
        broadcast(message, client);
        leave_room(client);
    } else {
        reply(client->client, 999);
    }
}

int receive_line(int client, char *buffer)
{
    size_t length = 0;
    int invalid = 0;
    while (1) {
        char c;
        ssize_t n = recv(client, &c, 1, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return 0;
        if (c == '\n') {
            if (length > 0 && buffer[length - 1] == '\r') length--;
            if (invalid || length > MAX_LINE) return -1;
            buffer[length] = '\0';
            return 1;
        }
        if (c == '\0') invalid = 1;
        if (length < MAX_LINE + 1) buffer[length++] = c;
        else invalid = 1;
    }
}

void *handle_client(void *arg)
{
    client_list *client = arg;
    char buffer[MAX_LINE + 2];
    int result;
    while ((result = receive_line(client->client, buffer)) != 0) {
        pthread_mutex_lock(&lock);
        if (result < 0) reply(client->client, 999);
        else process_command(client, buffer);
        pthread_mutex_unlock(&lock);
    }
    pthread_mutex_lock(&lock);
    if (client->nickname[0] != '\0') {
        snprintf(buffer, sizeof(buffer), "QUIT %s\r\n", client->nickname);
        broadcast(buffer, client);
        leave_room(client);
    }
    client_list **p = &client_head;
    while (*p != client) p = &(*p)->next;
    *p = client->next;
    close(client->client);
    free(client);
    pthread_mutex_unlock(&lock);
    return NULL;
}

int main(void)
{
    int server_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server_socket == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }
    struct sockaddr_in server_addr = {0};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(8080);
    server_addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1 ||
        listen(server_socket, 5) == -1) {
        perror("bind/listen");
        close(server_socket);
        return EXIT_FAILURE;
    }
    printf("Chatroom server listening on port 8080...\n");
    while (1) {
        int client_socket = accept(server_socket, NULL, NULL);
        if (client_socket == -1) {
            if (errno == EINTR) continue;
            perror("accept");
            break;
        }
        client_list *client = calloc(1, sizeof(client_list));
        if (client == NULL) {
            close(client_socket);
            continue;
        }
        client->client = client_socket;
        pthread_mutex_lock(&lock);
        client->next = client_head;
        client_head = client;
        pthread_mutex_unlock(&lock);
        pthread_t thread;
        if (pthread_create(&thread, NULL, handle_client, client) != 0) {
            pthread_mutex_lock(&lock);
            client_head = client->next;
            pthread_mutex_unlock(&lock);
            close(client_socket);
            free(client);
            continue;
        }
        pthread_detach(thread);
    }
    close(server_socket);
    return EXIT_FAILURE;
}
