#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { ROUNDS = 3 };
static bool child_turn = true;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t turn_changed = PTHREAD_COND_INITIALIZER;

static void printTurns(bool is_child)
{
    for (int i = 0; i < ROUNDS; ++i) {
        pthread_mutex_lock(&mutex);
        while (child_turn != is_child)
            pthread_cond_wait(&turn_changed, &mutex);

        pthread_mutex_unlock(&mutex);

        // 이진 플래그가 그대로라서 기다리는 동안 상대는 출력할 수 없다.
        struct timespec remaining = {1, 0};
        while (nanosleep(&remaining, &remaining) == -1 && errno == EINTR) {
        }

        pthread_mutex_lock(&mutex);
        puts(is_child ? "hello child" : "hello parent");
        fflush(stdout);
        child_turn = !child_turn;
        pthread_cond_signal(&turn_changed);
        pthread_mutex_unlock(&mutex);
    }
}

static void *runChild(void *arg)
{
    (void)arg;
    printTurns(true);
    return NULL;
}

int main(void)
{
    pthread_t child;
    int error = pthread_create(&child, NULL, runChild, NULL);
    if (error) {
        fprintf(stderr, "pthread_create: %s\n", strerror(error));
        return EXIT_FAILURE;
    }
    printTurns(false);
    error = pthread_join(child, NULL);
    if (error) {
        fprintf(stderr, "pthread_join: %s\n", strerror(error));
        return EXIT_FAILURE;
    }
    pthread_cond_destroy(&turn_changed);
    pthread_mutex_destroy(&mutex);
}
