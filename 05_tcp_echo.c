#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

enum { PORT = 9001 };

static void fail(const char *operation)
{
    perror(operation);
    exit(EXIT_FAILURE);
}

static void sendAll(int fd, const char *data, size_t length)
{
    while (length > 0) {
        ssize_t sent = send(fd, data, length, MSG_NOSIGNAL);
        if (sent < 0 && errno == EINTR)
            continue;
        if (sent <= 0)
            fail("send");
        data += sent;
        length -= (size_t)sent;
    }
}

static void receiveStream(int fd, int echo)
{
    char data[256];
    for (;;) {
        ssize_t received = recv(fd, data, sizeof data, 0);
        if (received < 0 && errno == EINTR)
            continue;
        if (received < 0)
            fail("recv");
        if (received == 0)
            return;
        fwrite(data, 1, (size_t)received, stdout);
        fflush(stdout);
        if (echo)
            sendAll(fd, data, (size_t)received);
    }
}

int main(int argc, char **argv)
{
    if (argc != 2 || (strcmp(argv[1], "server") && strcmp(argv[1], "client"))) {
        fprintf(stderr, "Usage: %s server|client\n", argv[0]);
        return EXIT_FAILURE;
    }

    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(PORT),
        .sin_addr = {.s_addr = htonl(INADDR_LOOPBACK)}
    };
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        fail("socket");

    if (strcmp(argv[1], "server") == 0) {
        int enabled = 1;
        if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof enabled) < 0)
            fail("setsockopt");
        if (bind(fd, (struct sockaddr *)&address, sizeof address) < 0)
            fail("bind");
        if (listen(fd, 1) < 0)
            fail("listen");
        printf("Listening on 127.0.0.1:%d\n", PORT);
        fflush(stdout);
        int client = accept(fd, NULL, NULL);
        if (client < 0)
            fail("accept");
        receiveStream(client, 1);
        close(client);
    } else {
        const char message[] = "hello socket\n";
        if (connect(fd, (struct sockaddr *)&address, sizeof address) < 0)
            fail("connect");
        sendAll(fd, message, sizeof message - 1);
        if (shutdown(fd, SHUT_WR) < 0)
            fail("shutdown");
        receiveStream(fd, 0);
    }
    close(fd);
}
