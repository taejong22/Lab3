#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

enum { PORT = 8080, MAX_LINE = 2048, MAX_HEADERS = 64, MAX_BODY = 8192 };

static void sendText(FILE *response, const char *status, const char *body)
{
    fprintf(response, "HTTP/1.1 %s\r\nConnection: close\r\n"
            "Content-Type: text/plain; charset=utf-8\r\n"
            "Content-Length: %zu\r\n\r\n%s", status, strlen(body), body);
}

static void fail(const char *operation)
{
    perror(operation);
    exit(EXIT_FAILURE);
}

static void runCgi(FILE *response, const char *method, const char *query,
                   const char *content_type, const char *body, size_t length)
{
    // 임시 파일로 CGI 표준 입출력을 연결해 파이프 양방향 대기를 피한다.
    FILE *input = tmpfile();
    FILE *output = tmpfile();
    if (!input || !output)
        goto failed;
    if (fwrite(body, 1, length, input) != length || fseek(input, 0, SEEK_SET))
        goto failed;

    char content_length[32];
    snprintf(content_length, sizeof content_length, "%zu", length);
    pid_t child = fork();
    if (child < 0)
        goto failed;

    if (child == 0) {
        if (dup2(fileno(input), STDIN_FILENO) < 0
            || dup2(fileno(output), STDOUT_FILENO) < 0
            || setenv("GATEWAY_INTERFACE", "CGI/1.1", 1) < 0
            || setenv("REQUEST_METHOD", method, 1) < 0
            || setenv("QUERY_STRING", query, 1) < 0
            || setenv("CONTENT_LENGTH", content_length, 1) < 0
            || setenv("CONTENT_TYPE", content_type, 1) < 0)
            _exit(126);
        fclose(input);
        fclose(output);
        execl("/bin/sh", "sh", "./07_echo_cgi.sh", (char *)NULL);
        _exit(127);
    }

    int status;
    pid_t waited;
    do {
        waited = waitpid(child, &status, 0);
    } while (waited < 0 && errno == EINTR);
    if (waited < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0
        || fseek(output, 0, SEEK_SET))
        goto failed;

    fputs("HTTP/1.1 200 OK\r\nConnection: close\r\n", response);
    char data[1024];
    size_t amount;
    while ((amount = fread(data, 1, sizeof data, output)) > 0) {
        if (fwrite(data, 1, amount, response) != amount)
            break;
    }
    fclose(input);
    fclose(output);
    return;

failed:
    if (input)
        fclose(input);
    if (output)
        fclose(output);
    sendText(response, "500 Internal Server Error", "CGI execution failed\n");
}

static bool readLine(FILE *request, char *line)
{
    if (!fgets(line, MAX_LINE, request))
        return false;
    size_t length = strlen(line);
    if (length < 2 || strcmp(line + length - 2, "\r\n"))
        return false;
    line[length - 2] = '\0';
    return true;
}

static void handleRequest(FILE *request, FILE *response)
{
    char line[MAX_LINE];
    char method[16], path[1024], version[16], extra;
    if (!readLine(request, line)
        || sscanf(line, "%15s %1023s %15s %c", method, path, version, &extra) != 3
        || (strcmp(version, "HTTP/1.1") && strcmp(version, "HTTP/1.0")))
        goto bad_request;

    bool is_post = strcmp(method, "POST") == 0;
    if (!is_post && strcmp(method, "GET")) {
        fputs("HTTP/1.1 405 Method Not Allowed\r\nAllow: GET, POST\r\n"
              "Connection: close\r\nContent-Length: 0\r\n\r\n", response);
        return;
    }

    size_t body_length = 0;
    bool has_length = false;
    char content_type[MAX_LINE] = "";
    for (int i = 0; ; ++i) {
        if (i >= MAX_HEADERS || !readLine(request, line))
            goto bad_request;
        if (!line[0])
            break;

        char *value = strchr(line, ':');
        if (!value || value == line)
            goto bad_request;
        *value++ = '\0';
        while (*value == ' ' || *value == '\t')
            ++value;

        if (!strcasecmp(line, "Transfer-Encoding"))
            goto bad_request;
        if (!strcasecmp(line, "Content-Type"))
            strcpy(content_type, value);
        if (!strcasecmp(line, "Content-Length")) {
            if (has_length || !isdigit((unsigned char)*value))
                goto bad_request;
            char *end;
            errno = 0;
            unsigned long length = strtoul(value, &end, 10);
            while (*end == ' ' || *end == '\t')
                ++end;
            if (*end)
                goto bad_request;
            if (errno == ERANGE || length > MAX_BODY) {
                sendText(response, "413 Payload Too Large", "Maximum body: 8192 bytes\n");
                return;
            }
            body_length = (size_t)length;
            has_length = true;
        }
    }

    if (is_post && !has_length) {
        sendText(response, "411 Length Required", "Content-Length required\n");
        return;
    }

    char body[MAX_BODY];
    if (body_length && fread(body, 1, body_length, request) != body_length)
        goto bad_request;

    char *query = strchr(path, '?');
    if (query)
        *query++ = '\0';
    else
        query = "";

    if (!strcmp(path, "/cgi-bin/echo")) {
        runCgi(response, method, query, content_type, body, body_length);
    } else if (!strcmp(path, "/")) {
        sendText(response, "200 OK", is_post ? "POST received\n" : "GET received\n");
    } else {
        sendText(response, "404 Not Found", "Unknown path\n");
    }
    return;

bad_request:
    sendText(response, "400 Bad Request", "Malformed or unsupported HTTP request\n");
}

int main(void)
{
    signal(SIGPIPE, SIG_IGN);
    int server = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (server < 0)
        fail("socket");

    int enabled = 1;
    if (setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof enabled) < 0)
        fail("setsockopt");

    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(PORT),
        .sin_addr = {.s_addr = htonl(INADDR_LOOPBACK)}
    };
    if (bind(server, (struct sockaddr *)&address, sizeof address) < 0)
        fail("bind");
    if (listen(server, 8) < 0)
        fail("listen");

    printf("HTTP server: http://127.0.0.1:%d\n", PORT);
    fflush(stdout);
    for (;;) {
        int client = accept(server, NULL, NULL);
        if (client < 0) {
            if (errno == EINTR)
                continue;
            fail("accept");
        }

        // 같은 TCP 소켓에 읽기와 쓰기용 스트림을 별도로 연다.
        int response_fd = dup(client);
        FILE *request = fdopen(client, "r");
        FILE *response = response_fd < 0 ? NULL : fdopen(response_fd, "w");
        if (request && response)
            handleRequest(request, response);

        if (response)
            fclose(response);
        else if (response_fd >= 0)
            close(response_fd);
        if (request)
            fclose(request);
        else
            close(client);
    }
}
