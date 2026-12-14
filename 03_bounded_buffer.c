#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CAPACITY = 3, PRODUCERS = 2, CONSUMERS = 2, ITEMS_PER_PRODUCER = 5 };

static int buffer[CAPACITY];
static int head, tail, count;
static bool production_done;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;
static pthread_cond_t not_full = PTHREAD_COND_INITIALIZER;

static void checkThread(int error)
{
    if (error) {
        fprintf(stderr, "pthread: %s\n", strerror(error));
        exit(EXIT_FAILURE);
    }
}

static void *produce(void *arg)
{
    int id = *(int *)arg;

    for (int i = 0; i < ITEMS_PER_PRODUCER; ++i) {
        int item = id * 100 + i;
        pthread_mutex_lock(&mutex);
        while (count == CAPACITY)
            pthread_cond_wait(&not_full, &mutex);

        buffer[tail] = item;
        tail = (tail + 1) % CAPACITY;
        ++count;
        printf("producer %d -> %d (count=%d)\n", id, item, count);
        pthread_cond_signal(&not_empty);
        pthread_mutex_unlock(&mutex);
    }
    return NULL;
}

static void *consume(void *arg)
{
    int id = *(int *)arg;

    for (;;) {
        pthread_mutex_lock(&mutex);
        while (count == 0 && !production_done)
            pthread_cond_wait(&not_empty, &mutex);

        if (count == 0) {
            pthread_mutex_unlock(&mutex);
            return NULL;
        }

        int item = buffer[head];
        head = (head + 1) % CAPACITY;
        --count;
        printf("consumer %d <- %d (count=%d)\n", id, item, count);
        pthread_cond_signal(&not_full);
        pthread_mutex_unlock(&mutex);
    }
}

int main(void)
{
    pthread_t producers[PRODUCERS], consumers[CONSUMERS];
    int producer_ids[PRODUCERS], consumer_ids[CONSUMERS];

    for (int i = 0; i < CONSUMERS; ++i) {
        consumer_ids[i] = i + 1;
        checkThread(pthread_create(&consumers[i], NULL, consume, &consumer_ids[i]));
    }
    for (int i = 0; i < PRODUCERS; ++i) {
        producer_ids[i] = i + 1;
        checkThread(pthread_create(&producers[i], NULL, produce, &producer_ids[i]));
    }
    for (int i = 0; i < PRODUCERS; ++i)
        checkThread(pthread_join(producers[i], NULL));

    pthread_mutex_lock(&mutex);
    production_done = true;
    pthread_cond_broadcast(&not_empty);
    pthread_mutex_unlock(&mutex);

    for (int i = 0; i < CONSUMERS; ++i)
        checkThread(pthread_join(consumers[i], NULL));

    pthread_cond_destroy(&not_empty);
    pthread_cond_destroy(&not_full);
    pthread_mutex_destroy(&mutex);
    puts("buffer drained");
}
