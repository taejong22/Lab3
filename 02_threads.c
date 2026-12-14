#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *runWorker(void *arg)
{
    int id = *(int *)arg;
    printf("worker %d started\n", id);
    return NULL;
}

int main(void)
{
    pthread_t threads[2];
    int ids[] = {1, 2};

    for (int i = 0; i < 2; ++i) {
        int error = pthread_create(&threads[i], NULL, runWorker, &ids[i]);
        if (error) {
            fprintf(stderr, "pthread_create: %s\n", strerror(error));
            exit(EXIT_FAILURE);
        }
    }

    for (int i = 0; i < 2; ++i) {
        int error = pthread_join(threads[i], NULL);
        if (error) {
            fprintf(stderr, "pthread_join: %s\n", strerror(error));
            exit(EXIT_FAILURE);
        }
    }

    puts("all workers joined");
}