#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 9000
#define MAX_CLIENTS 100
#define BUFFER_SIZE 1024

#define SOCKET_ERROR -1

int client_sockets[MAX_CLIENTS];
int client_count = 0;

pthread_mutex_t client_mutex = PTHREAD_MUTEX_INITIALIZER;

// 클라이언트 목록에서 소켓 제거
void removeClient(int client_socket) {
    pthread_mutex_lock(&client_mutex);

    for(int i = 0; i < client_count; i++) {
        if(client_sockets[i] == client_socket) {
            // 소켓 제거
            client_sockets[i] = client_sockets[client_count - 1];
            client_count--;
            break;
        }
    }

    pthread_mutex_unlock(&client_mutex);
}

// 다른 클라이언트에게 메시지 전송
void broadcastMessage(int sender_socket, const char* message, size_t length) {
    pthread_mutex_lock(&client_mutex);

    for(int i = 0; i < client_count; i++) {
        int client_socket = client_sockets[i];
        // 메시지를 보낸 클라이언트는 제외하고 전송
        if(client_socket != sender_socket) {
            send(client_socket, message, length, MSG_NOSIGNAL);
        }
    }

    pthread_mutex_unlock(&client_mutex);

}

// 클라이언트 담당 스레드의 실행 함수
void* handleClient(void* arg) {
    // 전달받은 클라이언트 소켓 번호 복사
    int client_socket = *(int*)arg;

    // 스레드 인자로 전달된 동적 메모리 해제
    free(arg);

    // 수신 버퍼 및 수신 데이터 크기 변수 선언
    char buffer[BUFFER_SIZE];
    ssize_t recv_size;

    while(1) {
        // 클라이언트로부터 메시지 수신
        recv_size = recv(client_socket, buffer, sizeof(buffer), 0);

        // 수신 오류 확인
        if(recv_size == SOCKET_ERROR) {
            perror("recv");
            break;
        }

        // 클라이언트 연결 종료 확인
        if(recv_size == 0) {
            break;
        }

        // 다른 클라이언트에게 메시지 전송
        broadcastMessage(client_socket, buffer, (size_t)recv_size);
    }

    // 클라이언트 소켓 목록에서 제거
    removeClient(client_socket);

    // 클라이언트 소켓 종료
    close(client_socket);

    printf("클라이언트 연결 종료: %d\n", client_socket);

    return NULL;
}

int main() {
    int server_socket, client_socket;

    struct sockaddr_in server_addr, client_addr;
    socklen_t client_addr_len = sizeof(client_addr);

    server_socket = socket(AF_INET, SOCK_STREAM, 0);

    // 서버 소켓 생성 성공 여부 확인
    if(server_socket == SOCKET_ERROR) {
        perror("socket");
        exit(EXIT_FAILURE);
    }
    // 소켓 주소 재사용 옵션 설정
    int opt = 1;
    if(setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == SOCKET_ERROR) {
        perror("setsockopt");
        close(server_socket);
        exit(EXIT_FAILURE);
    }

    // 서버 주소 구조체 초기화
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(PORT);

    // 서버 소켓에 IP 주소 및 포트 할당
    if(bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        perror("bind");
        close(server_socket);
        exit(EXIT_FAILURE);
    }


    // 연결 대기
    if(listen(server_socket, MAX_CLIENTS) == SOCKET_ERROR) {
        perror("listen");
        close(server_socket);
        exit(EXIT_FAILURE);
    }

    printf("서버 실행 성공\n");
    printf("포트 %d에서 대기 중\n", PORT);

    while (1)
    {
        // 클라이언트 주소 구조체 크기 초기화
        client_addr_len = sizeof(client_addr);

        // 클라이언트 연결 수락
        client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &client_addr_len);

        // 연결 수락 성공 여부 확인
        if(client_socket == SOCKET_ERROR) {
            perror("accept");
            continue; // 연결 수락 실패 시 루프 계속
        }

        // 뮤텍스 잠금
        pthread_mutex_lock(&client_mutex);

        // 최대 클라이언트 수 초과 여부 확인
        if(client_count >= MAX_CLIENTS) {
            // 초과 시 뮤텍스 해재 및 클라이언트 종료
            pthread_mutex_unlock(&client_mutex);
            close(client_socket);
            continue; // 최대 클라이언트 수 초과 시 루프 계속
        }

        // 클라이언트 소켓 배열에 소켓 추가
        client_sockets[client_count] = client_socket;

        // 클라이언트 수 증가
        client_count++;

        // 뮤텍스 해제
        pthread_mutex_unlock(&client_mutex);

        int *client_socket_ptr = malloc(sizeof(int));
        if(client_socket_ptr == NULL) {
            perror("malloc");
            removeClient(client_socket);
            close(client_socket);
            continue;
        }

        // 할당된 메모리에 클라이언트 소켓 번호 저장
        *client_socket_ptr = client_socket;

        // 클라이언트 담당 스레드 생성
        pthread_t thread;
        int result = pthread_create(&thread, NULL, handleClient, client_socket_ptr);

        // 스레드 생성 성공 여부 확인
        if(result != 0) {
            fprintf(stderr, "pthread_create: %s\n", strerror(result));
            removeClient(client_socket);
            free(client_socket_ptr);
            close(client_socket);
            continue;
        }

        // 스레드 분리
        pthread_detach(thread);

        printf("클라이언트 접속: %s:%d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
    }

    close(server_socket);
    pthread_mutex_destroy(&client_mutex);

    return 0;
}