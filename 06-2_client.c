#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define SERVER_IP "127.0.0.1"
#define PORT 9000
#define BUFFER_SIZE 1024

#define SOCKET_ERROR -1

void* receiveMessage(void* arg) {
    int client_socket = *(int*)arg;
    char recv_buffer[BUFFER_SIZE];
    ssize_t bytes_received;

    while(1) {
        // 서버로부터 메시지 수신
        bytes_received = recv(client_socket, recv_buffer, sizeof(recv_buffer) - 1, 0);
        if(bytes_received <= 0) {
            // 연결 종료 또는 오류 발생 시 루프 탈출
            break;
        }

        // 수신한 메시지 출력
        recv_buffer[bytes_received] = '\0'; // 문자열 종료 문자 추가
        printf("%s", recv_buffer);
    }

    return NULL;
}

int main() {
    int client_socket;
    struct sockaddr_in server_addr;
    char send_buffer[BUFFER_SIZE];

    // TCP 소켓 생성
    if((client_socket = socket(AF_INET, SOCK_STREAM, 0)) == SOCKET_ERROR) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    // 서버 주소 구조체 초기화
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr);

    // 서버 연결
    if(connect(client_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        perror("connect");
        close(client_socket);
        exit(EXIT_FAILURE);
    }

    printf("서버 연결 성공\n");

    // 수신 담당 스레드
    pthread_t receive_thread;
    int result = pthread_create(&receive_thread, NULL, receiveMessage, &client_socket);
    if(result != 0) {
        fprintf(stderr, "pthread_create: %s\n", strerror(result));
        close(client_socket);
        exit(EXIT_FAILURE);
    }

    while(1) {
        // 사용자 메시지 입력
        if(fgets(send_buffer, sizeof(send_buffer), stdin) == NULL) {
            break;
        }

        // 서버에 메시지 전송
        if(send(client_socket, send_buffer, strlen(send_buffer), MSG_NOSIGNAL) == SOCKET_ERROR) {
            perror("send");
            break;
        }
    }

    // 소켓 통신 종료
    shutdown(client_socket, SHUT_RDWR);

    // 수신 스레드 종료 대기
    pthread_join(receive_thread, NULL);

    // 소켓 자원 해제
    close(client_socket);

    return 0;
}