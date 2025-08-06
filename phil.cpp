#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#define N 5
#define THINKING 'T'
#define HUNGRY   'H'
#define EATING   'E'

typedef enum { TAKE, PUT } RequestType;

typedef struct {
    RequestType type;
    int id;
} Request;

#define MAX_QUEUE 100
Request queue[MAX_QUEUE];
int front = 0, rear = 0;

CRITICAL_SECTION cs;           // Для доступа к state[]
CRITICAL_SECTION queue_cs;     // Для очереди запросов
HANDLE queue_sem;              // Семафор: количество элементов в очереди

char state[N];
HANDLE sem[N];                 // Семафоры философов
HANDLE philosophers[N];        // Потоки философов

int total_time;
int phil_time;
LARGE_INTEGER start_time;

// Функции для времени
long long now_ms() {
    LARGE_INTEGER freq, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (now.QuadPart - start_time.QuadPart) * 1000 / freq.QuadPart;
}

void log_state(int id, char old_state, char new_state) {
    long long t = now_ms();
    printf("%lld:%d:%c->%c\n", t, id + 1, old_state, new_state);
}

void print_all_states() {
    EnterCriticalSection(&cs);
    printf("STATES: ");
    for (int i = 0; i < N; i++) {
        printf("%d:%c ", i + 1, state[i]);
    }
    printf("\n");
    LeaveCriticalSection(&cs);
}

void enqueue(Request r) {
    EnterCriticalSection(&queue_cs);
    queue[rear] = r;
    rear = (rear + 1) % MAX_QUEUE;
    LeaveCriticalSection(&queue_cs);
    ReleaseSemaphore(queue_sem, 1, NULL); // сигнал о новом запросе
}

Request dequeue() {
    Request r;
    EnterCriticalSection(&queue_cs);
    r = queue[front];
    front = (front + 1) % MAX_QUEUE;
    LeaveCriticalSection(&queue_cs);
    return r;
}

int left(int i) { return (i + N - 1) % N; }
int right(int i) { return (i + 1) % N; }

DWORD WINAPI servant_thread(LPVOID param) {
    while (1) {
        WaitForSingleObject(queue_sem, INFINITE);  // ожидаем элемент в очереди
        Request req = dequeue();

        EnterCriticalSection(&cs);
        if (req.type == TAKE) {
            if (state[req.id] == THINKING) {
                state[req.id] = HUNGRY;
                if (state[left(req.id)] != EATING && state[right(req.id)] != EATING) {
                    state[req.id] = EATING;
                    ReleaseSemaphore(sem[req.id], 1, NULL);
                }
            }
        }
        else if (req.type == PUT) {
            state[req.id] = THINKING;

            int l = left(req.id);
            int r = right(req.id);

            if (state[l] == HUNGRY &&
                state[left(l)] != EATING &&
                state[right(l)] != EATING) {
                state[l] = EATING;
                ReleaseSemaphore(sem[l], 1, NULL);
            }

            if (state[r] == HUNGRY &&
                state[left(r)] != EATING &&
                state[right(r)] != EATING) {
                state[r] = EATING;
                ReleaseSemaphore(sem[r], 1, NULL);
            }
        }
        LeaveCriticalSection(&cs);
    }
    return 0;
}

DWORD WINAPI philosopher_thread(LPVOID param) {
    int id = *(int*)param;
    free(param);

    while (1) {
        log_state(id, EATING, THINKING);
        Sleep(phil_time);

        if (now_ms() >= total_time) break;

        Request r1 = { TAKE, id };
        enqueue(r1);
        WaitForSingleObject(sem[id], INFINITE);

        if (now_ms() >= total_time) {
            Request r3 = { PUT, id };
            enqueue(r3);
            break;
        }

        log_state(id, THINKING, EATING);
        Sleep(phil_time);

        Request r2 = { PUT, id };
        enqueue(r2);
    }

    EnterCriticalSection(&cs);
    state[id] = THINKING;
    LeaveCriticalSection(&cs);

    return 0;
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        printf("Usage: %s <total_time_ms> <phil_time_ms>\n", argv[0]);
        return 1;
    }

    total_time = atoi(argv[1]);
    phil_time = atoi(argv[2]);

    QueryPerformanceCounter(&start_time);

    InitializeCriticalSection(&cs);
    InitializeCriticalSection(&queue_cs);
    queue_sem = CreateSemaphore(NULL, 0, MAX_QUEUE, NULL);  1

    for (int i = 0; i < N; i++) {
        sem[i] = CreateSemaphore(NULL, 0, 1, NULL);
        state[i] = THINKING;
    }111

    HANDLE servant = CreateThread(NULL, 0, servant_thread, NULL, 0, NULL);

    for (int i = 0; i < N; i++) {
        int* id = (int*)malloc(sizeof(int));
        *id = i;
        philosophers[i] = CreateThread(NULL, 0, philosopher_thread, id, 0, NULL);
    }

    WaitForMultipleObjects(N, philosophers, TRUE, INFINITE);

    int all_thinking;
    do {
        all_thinking = 1;
        EnterCriticalSection(&cs);
        for (int i = 0; i < N; i++) {
            if (state[i] != THINKING) {
                all_thinking = 0;
                break;
            }
        }
        LeaveCriticalSection(&cs);
        if (!all_thinking) Sleep(1);
    } while (!all_thinking);

    for (int i = 0; i < N; i++) {
        CloseHandle(philosophers[i]);
        CloseHandle(sem[i]);
    }

    TerminateThread(servant, 0);
    CloseHandle(servant);

    DeleteCriticalSection(&cs);
    DeleteCriticalSection(&queue_cs);
    CloseHandle(queue_sem);

    print_all_states();
    return 0;
}
