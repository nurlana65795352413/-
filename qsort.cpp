#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/time.h>
#include <time.h>
#include <assert.h>

#define THREAD_WORK_SIZE 2048

typedef struct {
    int from;
    int to;
} task_t;

typedef struct {
    int thread_N;
    int not_sorted_size;
    sem_t mutex_sem;
} global_data_t;

global_data_t global_data;
sem_t pool_sem;
sem_t queue_sem;

task_t* task_queue = NULL;
int queue_size = 0;
int queue_capacity = 0;
int* array = NULL;

int comparator(const void* x1, const void* x2) {
    return (*(int*)x1 - *(int*)x2);
}

void process_task(task_t task) {
    int from = task.from;
    int to = task.to;
    int size = to - from;

    if (size <= THREAD_WORK_SIZE) {
        if (size < 0) {
            return;
        }

        qsort(array + from, size, sizeof(int), comparator);

        sem_wait(&global_data.mutex_sem);
        global_data.not_sorted_size -= size;
        int all_sorted = global_data.not_sorted_size <= 0;
        sem_post(&global_data.mutex_sem);

        if (all_sorted) {
            for (int i = 0; i < global_data.thread_N; i++) {
                sem_post(&pool_sem);
            }
        }
        return;
    }

    int left = from;
    int right = to - 1;
    int pivot = (array[left] + array[right]) / 2;

    while (1) {
        while (array[left] < pivot) left++;
        while (array[right] > pivot) right--;

        if (left >= right) {
            task_t task_left = { from, right + 1 };
            task_t task_right = { right + 1, to };

            sem_wait(&queue_sem);
            if (queue_size + 2 > queue_capacity) {
                queue_capacity = queue_capacity == 0 ? global_data.thread_N * 2 : queue_capacity * 2;
                task_queue = (task_t*)realloc(task_queue, queue_capacity * sizeof(task_t));
            }
            task_queue[queue_size++] = task_left;
            task_queue[queue_size++] = task_right;
            sem_post(&queue_sem);

            sem_post(&pool_sem);
            sem_post(&pool_sem);
            return;
        }

        int temp = array[left];
        array[left] = array[right];
        array[right] = temp;
        left++;
        right--;
    }
}

void* thread_func(void* arg) {
    while (1) {
        sem_wait(&pool_sem);

        task_t task;
        int got_task = 0;

        sem_wait(&queue_sem);
        if (queue_size > 0) {
            task = task_queue[--queue_size];
            got_task = 1;
        }
        sem_post(&queue_sem);

        if (!got_task) break;

        process_task(task);
    }
    return NULL;
}

unsigned long to_ms(struct timespec* tm) {
    return ((unsigned long)tm->tv_sec * 1000 + (unsigned long)tm->tv_nsec / 1000000);
}

int main() {
    FILE* input_f = fopen("input.txt", "r");
    FILE* output_f = fopen("output.txt", "w");
    FILE* time_f = fopen("time.txt", "w");

    if (!input_f || !output_f || !time_f) {
        fprintf(stderr, "File error\n");
        return 1;
    }

    int thread_N, array_N;
    fscanf(input_f, "%d", &thread_N);
    fscanf(input_f, "%d", &array_N);
    fprintf(output_f, "%d\n%d\n", thread_N, array_N);

    array = (int*)malloc(array_N * sizeof(int));
    for (int i = 0; i < array_N; i++) {
        fscanf(input_f, "%d", &array[i]);
    }
    fclose(input_f);

    sem_init(&queue_sem, 0, 1);
    sem_init(&pool_sem, 0, 1);
    sem_init(&global_data.mutex_sem, 0, 1);

    global_data.thread_N = thread_N;
    global_data.not_sorted_size = array_N;

    task_t initial_task = { 0, array_N };
    queue_capacity = thread_N * 2;
    task_queue = (task_t*)malloc(queue_capacity * sizeof(task_t));
    task_queue[queue_size++] = initial_task;

    pthread_t* tids = (pthread_t*)malloc(thread_N * sizeof(pthread_t));
    for (int i = 0; i < thread_N; i++) {
        pthread_create(&tids[i], NULL, thread_func, NULL);
    }

    struct timespec tm_start, tm_end;
    clock_gettime(CLOCK_REALTIME, &tm_start);

    for (int i = 0; i < thread_N; i++) {
        pthread_join(tids[i], NULL);
    }

    clock_gettime(CLOCK_REALTIME, &tm_end);
    unsigned long ms = to_ms(&tm_end) - to_ms(&tm_start);
    printf("%lums\n", ms);
    fprintf(time_f, "%lu\n", ms);
    fclose(time_f);

    for (int i = 0; i < array_N - 1; i++) {
        assert(array[i] <= array[i + 1]);
    }

    for (int i = 0; i < array_N; i++) {
        fprintf(output_f, "%d ", array[i]);
    }
    fclose(output_f);

    free(array);
    free(task_queue);
    free(tids);
    sem_destroy(&queue_sem);
    sem_destroy(&pool_sem);
    sem_destroy(&global_data.mutex_sem);

    return 0;
}