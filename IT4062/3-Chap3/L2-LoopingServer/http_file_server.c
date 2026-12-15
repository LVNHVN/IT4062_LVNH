#define _XOPEN_SOURCE 700
#include <arpa/inet.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

static void send_all(int client, const void *data, size_t size)
{
    const char *p = data;
    while (size > 0) {
        ssize_t n = send(client, p, size, 0);
        if (n <= 0) return;
        p += n;
        size -= (size_t)n;
    }
}

static void respond(int client, const char *status, const char *type,
                    const void *body, size_t size)
{
    char header[512];
    int n = snprintf(header, sizeof(header),
                     "HTTP/1.1 %s\r\nContent-Type: %s\r\n"
                     "Content-Length: %zu\r\n\r\n",
                     status, type, size);
    send_all(client, header, (size_t)n);
    send_all(client, body, size);
}

static void error_page(int client, const char *status)
{
    char body[128];
    int n = snprintf(body, sizeof(body), "<h1>%s</h1>", status);
    respond(client, status, "text/html", body, (size_t)n);
}

static void listing(int client, const char *path, const char *url)
{
    DIR *dir = opendir(path);
    if (!dir) {
        error_page(client, "404 Not Found");
        return;
    }

    char *body = NULL;
    size_t size = 0;
    FILE *page = open_memstream(&body, &size);
    if (!page) {
        closedir(dir);
        error_page(client, "500 Internal Server Error");
        return;
    }

    char parent[2048];
    snprintf(parent, sizeof(parent), "/%s", url);
    char *slash = strrchr(parent, '/');
    if (slash == parent) parent[1] = '\0';
    else *slash = '\0';

    fprintf(page, "<!doctype html><html><body><ul>"
                  "<li><a href=\"%s\">[DIR] ..</a></li>", parent);

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        char child[PATH_MAX];
        struct stat info;
        snprintf(child, sizeof(child), "%s/%s", path, entry->d_name);
        if (stat(child, &info) != 0 || (!S_ISDIR(info.st_mode) && !S_ISREG(info.st_mode)))
            continue;
        fprintf(page, "<li><a href=\"/%s%s%s\">[%s] %s%s</a></li>",
                url, *url ? "/" : "", entry->d_name,
                S_ISDIR(info.st_mode) ? "DIR" : "FILE", entry->d_name,
                S_ISDIR(info.st_mode) ? "/" : "");
    }

    fprintf(page, "</ul></body></html>");
    fclose(page);
    closedir(dir);
    respond(client, "200 OK", "text/html; charset=utf-8", body, size);
    free(body);
}

static void handle_request(int client, const char *root)
{
    char request[4096] = {0};
    ssize_t n = recv(client, request, sizeof(request) - 1, 0);
    if (n <= 0) return;

    char method[16], url[2048];
    if (sscanf(request, "%15s %2047s", method, url) != 2) {
        error_page(client, "400 Bad Request");
        return;
    }
    if (strcmp(method, "GET") != 0) {
        error_page(client, "405 Method Not Allowed");
        return;
    }
    if (url[0] != '/') {
        error_page(client, "400 Bad Request");
        return;
    }

    char path[PATH_MAX];
    char *query = strpbrk(url, "?#");
    if (query) *query = '\0';
    size_t url_length = strlen(url);
    while (url_length > 1 && url[url_length - 1] == '/')
        url[--url_length] = '\0';
    snprintf(path, sizeof(path), "%s%s", root, url);

    struct stat info;
    if (stat(path, &info) != 0 || (!S_ISDIR(info.st_mode) && !S_ISREG(info.st_mode))) {
        error_page(client, "404 Not Found");
    } else if (S_ISDIR(info.st_mode)) {
        listing(client, path, url + 1);
    } else {
        FILE *file = fopen(path, "rb");
        if (!file) {
            error_page(client, "404 Not Found");
            return;
        }
        char header[512];
        int length = snprintf(header, sizeof(header),
                              "HTTP/1.1 200 OK\r\n"
                              "Content-Type: application/octet-stream\r\n"
                              "Content-Disposition: attachment; filename=\"%s\"\r\n"
                              "Content-Length: %lld\r\n\r\n",
                              strrchr(path, '/') + 1,
                              (long long)info.st_size);
        send_all(client, header, (size_t)length);
        char buffer[4096];
        size_t count;
        while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0)
            send_all(client, buffer, count);
        fclose(file);
    }
}

int main(void)
{
    char root[PATH_MAX];
    if (getcwd(root, sizeof(root)) == NULL) {
        perror("getcwd");
        return 1;
    }

    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) {
        perror("socket");
        return 1;
    }
    int option = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &option, sizeof(option));

    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_port = htons(8080);
    address.sin_addr.s_addr = htonl(INADDR_ANY);

   if (bind(listener, (struct sockaddr *)&address, sizeof(address)) == -1){
       perror("bind");
       close(listener);
       return 1;
   }
   if (listen(listener, 5) == -1){
       perror("listen");
       close(listener);
       return 1;
   }
    printf("HTTP server listening on port %d\n", 8080);

    while (1) {
        int client = accept(listener, NULL, NULL);
        if (client < 0) continue;
        handle_request(client, root);
        close(client);
    }
}
