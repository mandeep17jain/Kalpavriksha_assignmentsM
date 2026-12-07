#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#define HASH_SIZE 101
#define MAX_NAME 100
#define MAX_LINE 256

#define REAL_TIME 1

typedef enum
{
    NEW,
    READY,
    RUNNING,
    WAITING,
    TERMINATED
} ProcessState;

typedef struct PCB
{
    int pid;
    char name[MAX_NAME];

    int totalBurstTime;
    int remainingBurstTime;

    int ioStartTime;
    int ioDuration;
    int ioRemainingTime;
    int ioExecuted;

    int cpuExecuted;

    int arrivalTime;
    int completionTime;

    int isKilled;

    ProcessState state;

    struct PCB *hashNext;

    int entryNumber;
} PCB;

typedef struct QueueNode
{
    PCB *process;
    struct QueueNode *next;
} QueueNode;

typedef struct
{
    QueueNode *front;
    QueueNode *rear;
    int size;
} Queue;

typedef struct
{
    PCB *buckets[HASH_SIZE];
} HashMap;

typedef struct
{
    int pid;
    int killTime;
} KillEvent;

static Queue readyQueue;
static Queue waitingQueue;
static Queue terminatedQueue;

static HashMap processMap;

static PCB *runningProcess = NULL;

static int currentTime = 0;
static int totalProcesses = 0;
static int terminatedCount = 0;
static int currentEntry = 1;

static void initializeQueue(Queue *queue);
static int isQueueEmpty(Queue *queue);
static void enqueue(Queue *queue, PCB *process);
static PCB *dequeue(Queue *queue);
static int removeFromQueue(Queue *queue, int pid);

static void initializeHashMap(HashMap *map);
static int hashFunction(int pid);
static int insertProcess(HashMap *map, PCB *process);
static PCB *searchProcess(HashMap *map, int pid);

static void initializeProcess(PCB *process);
static void addProcess(PCB *process);

static void addTerminatedProcess(PCB *process);
static void terminateProcess(PCB *process, int killed);

static void handleKillEvents(KillEvent events[], int eventCount);
static void updateIOOperations(void);

static void executeTick(void);
static void runScheduler(KillEvent events[], int eventCount);

static void printProcessTable(void);
static void printState(ProcessState state);
static void printTimeline(const char *message, PCB *process);

static void sleepOneSecond(void);

static void freeAllMemory(void);

static int readInteger(const char *input, int *value);

void initializeQueue(Queue *queue)
{
    queue->front = NULL;
    queue->rear = NULL;
    queue->size = 0;
}

int isQueueEmpty(Queue *queue)
{
    return queue->front == NULL;
}

void enqueue(Queue *queue, PCB *process)
{
    QueueNode *newNode = malloc(sizeof(QueueNode));

    if (newNode == NULL)
    {
        printf("Memory allocation failed.\n");
        exit(EXIT_FAILURE);
    }

    newNode->process = process;
    newNode->next = NULL;

    if (isQueueEmpty(queue))
    {
        queue->front = newNode;
        queue->rear = newNode;
    }
    else
    {
        queue->rear->next = newNode;
        queue->rear = newNode;
    }

    queue->size++;
}

PCB *dequeue(Queue *queue)
{
    if (isQueueEmpty(queue))
    {
        return NULL;
    }

    QueueNode *temp = queue->front;

    PCB *process = temp->process;

    queue->front = queue->front->next;

    if (queue->front == NULL)
    {
        queue->rear = NULL;
    }

    free(temp);

    queue->size--;

    return process;
}

int removeFromQueue(Queue *queue, int pid)
{
    QueueNode *current = queue->front;
    QueueNode *previous = NULL;

    while (current != NULL)
    {
        if (current->process->pid == pid)
        {
            if (previous == NULL)
            {
                queue->front = current->next;
            }
            else
            {
                previous->next = current->next;
            }

            if (queue->rear == current)
            {
                queue->rear = previous;
            }

            free(current);

            queue->size--;

            return 1;
        }

        previous = current;
        current = current->next;
    }

    return 0;
}

void initializeHashMap(HashMap *map)
{
    for (int i = 0; i < HASH_SIZE; i++)
    {
        map->buckets[i] = NULL;
    }
}

int hashFunction(int pid)
{
    unsigned int key = (unsigned int)pid;

    return (int)(key % HASH_SIZE);
}

int insertProcess(HashMap *map, PCB *process)
{
    int index = hashFunction(process->pid);

    PCB *current = map->buckets[index];

    while (current != NULL)
    {
        if (current->pid == process->pid)
        {
            return 0;
        }

        current = current->hashNext;
    }

    process->hashNext = map->buckets[index];

    map->buckets[index] = process;

    return 1;
}

PCB *searchProcess(HashMap *map, int pid)
{
    int index = hashFunction(pid);

    PCB *current = map->buckets[index];

    while (current != NULL)
    {
        if (current->pid == pid)
        {
            return current;
        }

        current = current->hashNext;
    }

    return NULL;
}

void initializeProcess(PCB *process)
{
    process->remainingBurstTime = process->totalBurstTime;

    process->ioRemainingTime = process->ioDuration;

    process->cpuExecuted = 0;

    process->ioExecuted = 0;

    process->arrivalTime = 0;

    process->completionTime = -1;

    process->isKilled = 0;

    process->state = NEW;

    process->hashNext = NULL;
}

void addProcess(PCB *process)
{
    if (!insertProcess(&processMap, process))
    {
        printf("Duplicate PID %d. Process rejected.\n", process->pid);

        free(process);

        return;
    }

    enqueue(&readyQueue, process);

    process->state = READY;
    process->entryNumber = currentEntry;

    totalProcesses++;
    currentEntry++;

    printf("Process created: PID=%d, Name=%s\n", process->pid, process->name);
}

void addTerminatedProcess(PCB *process)
{
    process->state = TERMINATED;

    enqueue(&terminatedQueue, process);

    terminatedCount++;
}

void terminateProcess(PCB *process, int killed)
{
    if (process == NULL || process->state == TERMINATED)
    {
        return;
    }

    removeFromQueue(&readyQueue, process->pid);

    removeFromQueue(&waitingQueue, process->pid);

    if (runningProcess == process)
    {
        runningProcess = NULL;
    }

    process->completionTime = currentTime;

    if (killed)
    {
        process->isKilled = 1;

        printf("[TIME %d] Process %d (%s) KILLED.\n", currentTime, process->pid, process->name);
    }
    else
    {
        printf("[TIME %d] Process %d (%s) COMPLETED.\n", currentTime, process->pid, process->name);
    }

    addTerminatedProcess(process);
}

void handleKillEvents(KillEvent events[], int eventCount)
{
    for (int i = 0; i < eventCount; i++)
    {
        if (events[i].killTime != currentTime)
        {
            continue;
        }

        PCB *process = searchProcess(&processMap, events[i].pid);

        if (process == NULL)
        {
            printf("[TIME %d] KILL ignored: PID %d not found.\n", currentTime, events[i].pid);

            continue;
        }

        if (process->state == TERMINATED)
        {
            printf("[TIME %d] KILL ignored: PID %d already terminated.\n", currentTime, events[i].pid);

            continue;
        }

        terminateProcess(process, 1);
    }
}

void updateIOOperations(void)
{
    int count = waitingQueue.size;

    for (int i = 0; i < count; i++)
    {
        PCB *process = dequeue(&waitingQueue);

        if (process == NULL)
        {
            break;
        }

        process->ioRemainingTime--;

        if (process->ioRemainingTime <= 0)
        {
            printf("[TIME %d] I/O completed for PID %d (%s).\n", currentTime, process->pid, process->name);

            process->state = READY;

            enqueue(&readyQueue, process);
        }
        else
        {
            enqueue(&waitingQueue, process);
        }
    }
}

void printTimeline(const char *message, PCB *process)
{
    if (process != NULL)
    {
        printf("[TIME %d] %s | PID: %d | Name: %s\n", currentTime, message, process->pid, process->name);
    }
    else
    {
        printf("[TIME %d] %s\n",
               currentTime,
               message);
    }
}

void sleepOneSecond(void)
{
#if REAL_TIME

#ifdef _WIN32
    Sleep(1000);
#else
    sleep(1);
#endif

#endif
}

void executeTick(void)
{
    if (runningProcess == NULL)
    {
        if (!isQueueEmpty(&readyQueue))
        {
            runningProcess = dequeue(&readyQueue);

            runningProcess->state = RUNNING;

            printTimeline("CPU started", runningProcess);
        }
        else
        {
            printTimeline("CPU IDLE", NULL);
        }
    }

    PCB *process = runningProcess;

    if (process != NULL)
    {
        process->remainingBurstTime--;

        process->cpuExecuted++;

        printTimeline("Executing", process);
    }

    currentTime++;

    updateIOOperations();

    if (process != NULL)
    {

        if (!process->ioExecuted &&
            process->ioDuration > 0 &&
            process->cpuExecuted == process->ioStartTime &&
            process->remainingBurstTime > 0)
        {
            process->ioExecuted = 1;

            process->state = WAITING;

            process->ioRemainingTime = process->ioDuration;

            printTimeline("I/O requested; moving to WAITING", process);

            enqueue(&waitingQueue, process);

            runningProcess = NULL;
        }

        else if (process->remainingBurstTime == 0)
        {
            runningProcess = NULL;

            terminateProcess(process, 0);
        }
    }

    sleepOneSecond();
}

void runScheduler(KillEvent events[], int eventCount)
{
    printf("\n========== FCFS SCHEDULER STARTED ==========\n\n");

    while (terminatedCount < totalProcesses)
    {
        handleKillEvents(events, eventCount);

        if (terminatedCount == totalProcesses)
        {
            break;
        }

        executeTick();
    }

    printf("\n========== ALL PROCESSES TERMINATED ==========\n");
    printf("Total simulation time: %d units\n", currentTime);
}

void printProcessTable(void)
{
    printf("\n\n================ FINAL PROCESS REPORT ================\n\n");

    printf("%-8s %-15s %-10s %-8s %-12s %-12s %-12s\n",
           "PID",
           "Name",
           "CPU",
           "IO",
           "Status",
           "Turnaround",
           "Waiting");

    printf("--------------------------------------------------------------------------\n");

    int checkEntry = 1;

    while (checkEntry < currentEntry)
    {
        QueueNode *current = terminatedQueue.front;

        while (current != NULL)
        {
            PCB *process = current->process;
            if (process->entryNumber == checkEntry)
            {
                int turnaround = process->completionTime - process->arrivalTime;

                int waiting = turnaround - process->totalBurstTime;

                printf("%-8d %-15s %-10d %-8d ",
                       process->pid,
                       process->name,
                       process->totalBurstTime,
                       process->ioDuration);

                if (process->isKilled)
                {
                    printf("%-9s %-3d %-12s %-12s\n", "KILLED at", process->completionTime, "-", "-");
                }
                else
                {
                    printf("%-13s %-12d %-12d\n", "OK", turnaround, waiting);
                }

                checkEntry++;
            }
            current = current->next;
        }
    }

    printf("\n=======================================================\n");
}

void freeAllMemory(void)
{

    Queue *queues[] =
        {
            &readyQueue,
            &waitingQueue,
            &terminatedQueue};

    for (int i = 0; i < 3; i++)
    {
        QueueNode *current = queues[i]->front;

        while (current != NULL)
        {
            QueueNode *temp = current;

            current = current->next;

            free(temp);
        }

        queues[i]->front = NULL;
        queues[i]->rear = NULL;
        queues[i]->size = 0;
    }

    for (int i = 0; i < HASH_SIZE; i++)
    {
        PCB *current = processMap.buckets[i];

        while (current != NULL)
        {
            PCB *temp = current;

            current = current->hashNext;

            free(temp);
        }

        processMap.buckets[i] = NULL;
    }
}

int readInteger(const char *input, int *value)
{
    char *end;

    errno = 0;

    long number = strtol(input, &end, 10);

    if (input == end)
    {
        return 0;
    }

    if (*end != '\0')
    {
        return 0;
    }

    if (errno == ERANGE ||
        number < INT_MIN ||
        number > INT_MAX)
    {
        return 0;
    }

    *value = (int)number;

    return 1;
}

int main(void)
{
    initializeQueue(&readyQueue);
    initializeQueue(&waitingQueue);
    initializeQueue(&terminatedQueue);

    initializeHashMap(&processMap);

    KillEvent *events = NULL;
    int eventCount = 0;
    int eventCapacity = 0;

    char line[MAX_LINE];

    printf("============================================\n");
    printf("       FCFS OS PROCESS SCHEDULER\n");
    printf("============================================\n");

    printf("\nEnter process details in this format:\n");
    printf("<name> <PID> <CPU_Burst> <IO_Start> <IO_Duration>\n");

    printf("\nEnter kill events in this format:\n");
    printf("KILL <PID> <Kill_Time>\n");

    printf("\nEnter END when all input is complete.\n");

    while (fgets(line, sizeof(line), stdin) != NULL)
    {
        char command[MAX_NAME];
        char extra;
        int fields = 0;

        if (sscanf(line, " %99s", command) != 1)
        {
            continue;
        }

        if (strcmp(command, "END") == 0)
        {
            break;
        }

        if (strcmp(command, "KILL") == 0 || strcmp(command, "kill") == 0)
        {
            char pidInput[32];
            char timeInput[32];

            KillEvent event;

            fields = sscanf(line, " %*s %31s %31s %c", pidInput, timeInput, &extra);

            if (fields != 2)
            {
                printf("Invalid KILL command. Try again.\n");
                continue;
            }

            int pid;
            int killTime;

            if (!readInteger(pidInput, &pid) || !readInteger(timeInput, &killTime))
            {
                printf("Invalid integer in KILL command.\n");
                continue;
            }

            if (pid <= 0 || killTime < 0)
            {
                printf("Invalid PID or kill time.\n");
                continue;
            }

            event.pid = pid;
            event.killTime = killTime;

            if (eventCount == eventCapacity)
            {
                int newCapacity = (eventCapacity == 0) ? 4 : eventCapacity * 2;

                KillEvent *temp = realloc(events, newCapacity * sizeof(KillEvent));

                if (temp == NULL)
                {
                    printf("Memory allocation failed.\n");

                    free(events);
                    freeAllMemory();

                    return EXIT_FAILURE;
                }

                events = temp;
                eventCapacity = newCapacity;
            }

            events[eventCount++] = event;

            continue;
        }

        char processName[MAX_NAME];

        char pidInput[32];
        char burstInput[32];
        char ioStartInput[32];
        char ioDurationInput[32];

        fields = sscanf(line,
                        " %99s %31s %31s %31s %31s %c",
                        processName,
                        pidInput,
                        burstInput,
                        ioStartInput,
                        ioDurationInput,
                        &extra);

        if (fields != 5)
        {
            printf("Invalid process input. Try again.\n");
            continue;
        }

        int pid;
        int burst;

        if (!readInteger(pidInput, &pid) || !readInteger(burstInput, &burst))
        {
            printf("PID and CPU burst must be integers.\n");
            continue;
        }

        if (pid <= 0 || burst <= 0)
        {
            printf("PID and CPU burst must be positive.\n");
            continue;
        }

        int ioStart;
        int ioDuration;

        if (strcmp(ioStartInput, "-") == 0 && strcmp(ioDurationInput, "-") == 0)
        {
            ioStart = -1;
            ioDuration = 0;
        }
        else
        {
            int start;
            int duration;

            if (!readInteger(ioStartInput, &start) || !readInteger(ioDurationInput, &duration))
            {
                printf("I/O values must be integers.\n");
                continue;
            }

            if (start == 0 && duration == 0)
            {
                ioStart = -1;
                ioDuration = 0;
            }
            else
            {
                if (start <= 0 || duration <= 0 || start >= burst)
                {
                    printf("Invalid I/O details. Try again.\n");
                    continue;
                }

                ioStart = start;
                ioDuration = duration;
            }
        }

        PCB *process = malloc(sizeof(PCB));

        if (process == NULL)
        {
            printf("Memory allocation failed.\n");

            free(events);
            freeAllMemory();

            return EXIT_FAILURE;
        }

        strcpy(process->name, processName);

        process->pid = pid;
        process->totalBurstTime = burst;

        process->ioStartTime = ioStart;
        process->ioDuration = ioDuration;

        initializeProcess(process);

        addProcess(process);
    }

    if (totalProcesses == 0)
    {
        printf("\nNo valid processes were entered.\n");

        free(events);
        freeAllMemory();

        return 0;
    }

    for (int i = 0; i < eventCount - 1; i++)
    {
        for (int j = i + 1; j < eventCount; j++)
        {
            if (events[i].killTime > events[j].killTime)
            {
                KillEvent temp = events[i];

                events[i] = events[j];

                events[j] = temp;
            }
        }
    }

    printf("\nTotal processes created: %d\n", totalProcesses);

    printf("Total kill events: %d\n", eventCount);

    runScheduler(events, eventCount);

    printProcessTable();

    free(events);

    freeAllMemory();

    return 0;
}