#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <string.h>

#define MIN_ELEMENT 1
#define MAX_ELEMENT 100000
#define MIN_PRODUCER 1
#define MAX_PRODUCER 10
#define MIN_CONSUMER 1
#define MAX_CONSUMER 10
#define MIN_CAPACITY 1
#define MAX_CAPACITY 1000

#define MAX_INPUT 1100000
#define TOTAL_FIRST_INPUT 4

typedef struct
{
    int capacity;
    int totalProducers;
    int totalConsumers;
    int totalElements;

    int *elements;
} PC_Values;

typedef struct
{
    int start;
    int end;
} ProducerArgs;

PC_Values inputValues;

static int *buffer = NULL;
static int front, rear, count;
static int totalConsumed = 0;
static long long consumedSum = 0;

pthread_mutex_t mutex;
pthread_cond_t notFull;
pthread_cond_t notEmpty;

static int initializeBuffer(int capacity);
static void insert(int value);
static void removeElement();
static void *producer(void *args);
static void *consumer(void *args);
static void destroyBuffer();
static int readLine(char *input, size_t size);
static int readInteger(char *input, int *value);
static int validateAndAssign(int tokenIndex, int tempValue, PC_Values *inputValues);

int readLine(char *input, size_t size)
{
    if (fgets(input, size, stdin) == NULL)
    {
        return 0;
    }

    char *ch = strchr(input, '\n');
    if (ch != NULL)
    {
        *ch = '\0';
        return 1;
    }

    int c = getchar();
    if (c == '\n' || c == EOF)
    {
        return 1;
    }

    while ((c = getchar()) != '\n' && c != EOF)
    {
    }

    return 0;
}

int readInteger(char *input, int *value)
{
    char *endPointer;
    long number;

    while (isspace((unsigned char)*input))
        input++;

    if (*input == '\0')
        return 0;

    errno = 0;
    number = strtol(input, &endPointer, 10);

    if (input == endPointer)
        return 0;

    while (isspace((unsigned char)*endPointer))
        endPointer++;

    if (*endPointer != '\0')
        return 0;

    if (errno == ERANGE || number > INT_MAX || number < INT_MIN)
        return 0;

    if (number <= 0)
        return 0;

    *value = (int)number;
    return 1;
}

int initializeBuffer(int capacity)
{
    front = 0;
    rear = 0;
    count = 0;

    buffer = malloc((size_t)capacity * sizeof(int));
    if (buffer == NULL)
    {
        printf("Error: Memory Allocation failed\n");
        return 0;
    }

    if (pthread_mutex_init(&mutex, NULL) != 0)
    {
        printf("Error: initialization failed\n");
        free(buffer);
        return 0;
    }

    if (pthread_cond_init(&notFull, NULL) != 0)
    {
        printf("Error: initialization failed\n");
        pthread_mutex_destroy(&mutex);
        free(buffer);
        return 0;
    }

    if (pthread_cond_init(&notEmpty, NULL) != 0)
    {
        printf("Error: initialization failed\n");
        free(buffer);
        pthread_mutex_destroy(&mutex);
        pthread_cond_destroy(&notFull);
        return 0;
    }
    return 1;
}

int pCompleted = 0;

void insert(int value)
{
    buffer[rear] = value;
    rear = (rear + 1) % inputValues.capacity;
    count++;
}

void removeElement()
{
    totalConsumed++;
    consumedSum = consumedSum + buffer[front];
    front = (front + 1) % inputValues.capacity;
    count--;
}

void *producer(void *args)
{
    ProducerArgs *pArg = (ProducerArgs *)args;

    for (int i = pArg->start; i < pArg->end; i++)
    {
        pthread_mutex_lock(&mutex);
        while (count == inputValues.capacity)
        {
            pthread_cond_wait(&notFull, &mutex);
        }
        insert(inputValues.elements[i]);
        pthread_cond_signal(&notEmpty);
        pthread_mutex_unlock(&mutex);
    }
    pthread_mutex_lock(&mutex);
    pCompleted++;
    pthread_cond_broadcast(&notEmpty);
    pthread_mutex_unlock(&mutex);
    return NULL;
}

void *consumer(void *args)
{
    while (1)
    {
        pthread_mutex_lock(&mutex);
        while (count == 0 && pCompleted < inputValues.totalProducers)
        {
            pthread_cond_wait(&notEmpty, &mutex);
        }

        if (count == 0 && pCompleted == inputValues.totalProducers)
        {
            pthread_mutex_unlock(&mutex);
            break;
        }
        removeElement();
        pthread_cond_broadcast(&notFull);
        pthread_mutex_unlock(&mutex);
    }

    return NULL;
}

void destroyBuffer()
{
    pthread_cond_destroy(&notFull);
    pthread_cond_destroy(&notEmpty);
    pthread_mutex_destroy(&mutex);
    free(buffer);
    buffer = NULL;
}

int validateAndAssign(int tokenIndex, int tempValue, PC_Values *inputValues)
{
    switch (tokenIndex)
    {
    case 0:
        if (tempValue < MIN_ELEMENT || tempValue > MAX_ELEMENT)
        {
            printf("Error: Number of elements must be in between %d and %d\n", MIN_ELEMENT, MAX_ELEMENT);
            return 0;
        }
        else
        {
            inputValues->totalElements = tempValue;
        }
        break;

    case 1:
        if (tempValue < MIN_PRODUCER || tempValue > MAX_PRODUCER)
        {
            printf("Error: Number of Producers must be in between %d and %d\n", MIN_PRODUCER, MAX_PRODUCER);
            return 0;
        }
        else
        {
            inputValues->totalProducers = tempValue;
        }
        break;

    case 2:
        if (tempValue < MIN_CONSUMER || tempValue > MAX_CONSUMER)
        {
            printf("Error: Number of Consumers must be in between %d and %d\n", MIN_CONSUMER, MAX_CONSUMER);
            return 0;
        }
        else
        {
            inputValues->totalConsumers = tempValue;
        }
        break;

    case 3:
        if (tempValue < MIN_CAPACITY || tempValue > MAX_CAPACITY)
        {
            printf("Error: Capacity must be in between %d and %d\n", MIN_CAPACITY, MAX_CAPACITY);
            return 0;
        }
        else
        {
            inputValues->capacity = tempValue;
        }
        break;
    }
    return 1;
}

int main(void)
{
    char input[MAX_INPUT];
    if (!readLine(input, sizeof(input)))
    {
        printf("Error: Invalid or too long input\n");
        return 1;
    }

    int tokenIndex = 0;
    char *token = strtok(input, " \n\t");
    while (token != NULL)
    {
        if (tokenIndex >= 4)
        {
            printf("Error: Extra input found\n");
            return 1;
        }
        int tempValue;
        if (!readInteger(token, &tempValue))
        {
            printf("Invalid Integer or Negative integer\n");
            return 1;
        }
        if (validateAndAssign(tokenIndex, tempValue, &inputValues))
        {
            tokenIndex++;
            token = strtok(NULL, " \n\t");
        }
        else
        {
            return 1;
        }
    }
    if (tokenIndex != TOTAL_FIRST_INPUT)
    {
        printf("Error: Less number of input than required\n");
        return 1;
    }

    if (!readLine(input, sizeof(input)))
    {
        printf("Error: Invalid or too long input\n");
        return 1;
    }

    inputValues.elements = malloc((size_t)inputValues.totalElements * sizeof(int)); 
    if (inputValues.elements == NULL)
    {
        printf("Error: Memory allocation failed\n");
        return 1;
    }

    tokenIndex = 0;
    token = strtok(input, " \n\t");
    while (token != NULL)
    {
        if (tokenIndex >= inputValues.totalElements)
        {
            printf("Error: Extra elements found\n");
            free(inputValues.elements);
            return 1;
        }
        int tempValue;
        if (!readInteger(token, &tempValue))
        {
            printf("Error: Invalid integer or negative integer\n");
            free(inputValues.elements);
            return 1;
        }
        inputValues.elements[tokenIndex++] = tempValue;
        token = strtok(NULL, " \n\t");
    }
    if (tokenIndex != inputValues.totalElements)
    {
        printf("Error: Less elements entered than required\n");
        free(inputValues.elements);
        return 1;
    }

    int totalThreads = inputValues.totalProducers + inputValues.totalConsumers;
    pthread_t *threads = malloc((size_t)totalThreads * sizeof(pthread_t));
    if (threads == NULL)
    {
        printf("Error: Memory allocation failed\n");
        free(inputValues.elements);
        return 1;
    }
    ProducerArgs *prodArg = malloc((size_t)inputValues.totalProducers * sizeof(ProducerArgs));
    if (prodArg == NULL)
    {
        printf("Error: Memory allocation failed\n");
        free(inputValues.elements);
        free(threads);
        return 1;
    }

    if (!initializeBuffer(inputValues.capacity))
    {
        free(inputValues.elements);
        free(threads);
        free(prodArg);
        return 1;
    }

    int createdThreads = 0;
    int createdConsumers = 0;

    for (int consumerIndex = 0; consumerIndex < inputValues.totalConsumers; consumerIndex++)
    {
        int result = pthread_create(&threads[createdThreads], NULL, consumer, NULL);

        if (result != 0)
        {
            printf("Consumer creation failed: %d\n", result);
            continue;
        }

        createdThreads++;
        createdConsumers++;
    }

    if (createdConsumers == 0)
    {
        printf("Error: No consumer thread created.\n");

        destroyBuffer();
        free(inputValues.elements);
        free(threads);
        free(prodArg);

        return 1;
    }

    int base = inputValues.totalElements / inputValues.totalProducers;
    int remainder = inputValues.totalElements % inputValues.totalProducers;

    int start = 0;

    for (int producerIndex = 0; producerIndex < inputValues.totalProducers; producerIndex++)
    {
        int tempStart = base;

        if (producerIndex < remainder)
        {
            tempStart++;
        }

        prodArg[producerIndex].start = start;
        prodArg[producerIndex].end = start + tempStart;

        int result = pthread_create(&threads[createdThreads], NULL, producer, &prodArg[producerIndex]);

        if (result != 0)
        {
            printf("Producer creation failed: %d\n", result);
            producer(&prodArg[producerIndex]);
        }
        else
        {
            createdThreads++;
        }
        start += tempStart;
    }

    int joinFailed = 0;
    for (int threadIndex = 0; threadIndex < createdThreads; threadIndex++)
    {
        int result = pthread_join(threads[threadIndex], NULL);

        if (result != 0)
        {
            printf("Thread join failed: %d\n", result);
            joinFailed = 1;
        }
    }
    if (joinFailed)
    {
        printf("Error: Unable to confirm termination of all threads.\n");
        exit(EXIT_FAILURE);
    }

    if (totalConsumed != inputValues.totalElements)
    {
        fprintf(stderr, "Error: Not all elements were consumed.\n");
        destroyBuffer();
        free(inputValues.elements);
        free(threads);
        free(prodArg);
        return 1;
    }

    printf("Total element consumed: %d\n", totalConsumed);
    printf("Sum of elements consumed: %lld\n", consumedSum);

    destroyBuffer();

    free(inputValues.elements);
    free(threads);
    free(prodArg);

    return 0;
}