#include <stdio.h>
#include <netdb.h>
#include <string.h>
#include <arpa/inet.h>

int main(int argc, char *argv[])
{
    struct addrinfo *res, *p;
    int ret = getaddrinfo(argv[1], "http", NULL, &res);
    if (ret != 0 || res == NULL)
    {
        printf("Failed to get IP.\n");
        return 1;
    }

    printf("Domain: %s\n", argv[1]);

    p = res;
    while (p != NULL)
    {
        char buf[INET6_ADDRSTRLEN];

        if (p->ai_family == AF_INET)
        {
            struct sockaddr_in addr;
            memcpy(&addr, p->ai_addr, p->ai_addrlen);
            unsigned char *bytes = (unsigned char *)&addr.sin_addr.s_addr;

            inet_ntop(AF_INET, &addr.sin_addr, buf, sizeof(buf));

            printf("IPv4\n");
            printf("IP: %s\n", buf);
            printf("Port: %d\n", ntohs(addr.sin_port));
            printf("IP bytes: %d %d %d %d\n", bytes[0], bytes[1], bytes[2], bytes[3]);
            printf("Network value: 0x%08x\n", addr.sin_addr.s_addr);
            printf("Host value: 0x%08x\n", ntohl(addr.sin_addr.s_addr));
        }
        else if (p->ai_family == AF_INET6)
        {
            struct sockaddr_in6 addr6;
            memcpy(&addr6, p->ai_addr, p->ai_addrlen);

            inet_ntop(AF_INET6, &addr6.sin6_addr, buf, sizeof(buf));

            printf("IPv6\n");
            printf("IP: %s\n", buf);
            printf("Port: %d\n", ntohs(addr6.sin6_port));
        }
        p = p->ai_next;
    }
    freeaddrinfo(res);

    struct sockaddr_in test_addr;
    memset(&test_addr, 0, sizeof(test_addr));
    test_addr.sin_family = AF_INET;
    inet_pton(AF_INET, "192.168.1.10", &test_addr.sin_addr);
    test_addr.sin_port = htons(5555);

    char test_buf[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &test_addr.sin_addr, test_buf, sizeof(test_buf));

    printf("Test sockaddr_in:\n");
    printf("IP: %s\n", test_buf);
    printf("Port: %d\n", ntohs(test_addr.sin_port));

    return 0;
}