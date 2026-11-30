
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <errno.h>

#define MAX_CAPACITY 1000
#define MIN_CAPACITY 1
#define INPUT_BUFFER_SIZE 4096
#define MAKE_DOUBLE 2
#define MAKE_ODD 1
#define MAX_TOKENS 4

typedef struct Node {
    int key;
    char *data;

    struct Node *prev;
    struct Node *next;
} Node;

typedef struct HashEntry {
    int key;
    Node *node;

    struct HashEntry *next;
} HashEntry;

typedef struct LRUCache {
    int capacity;
    int size;

    Node *head;
    Node *tail;

    HashEntry **hashTable;
    int tableSize;
} LRUCache;

static int hashFunction(const LRUCache *cache, int key)
{
    unsigned int hash = (unsigned int)key;

    return (int)(hash % (unsigned int)cache->tableSize);
}

static Node *hashSearch(const LRUCache *cache, int key)
{
    int index = hashFunction(cache, key);

    HashEntry *current = cache->hashTable[index];

    while (current != NULL) {
        if (current->key == key) {
            return current->node;
        }

        current = current->next;
    }

    return NULL;
}

static void hashDelete(LRUCache *cache, int key)
{
    int index = hashFunction(cache, key);

    HashEntry *current = cache->hashTable[index];
    HashEntry *previous = NULL;

    while (current != NULL) {

        if (current->key == key) {

            if (previous == NULL) {
                cache->hashTable[index] = current->next;
            }
            else {
                previous->next = current->next;
            }

            free(current);
            return;
        }

        previous = current;
        current = current->next;
    }
}

static void insertAtHead(LRUCache *cache, Node *node)
{
    node->prev = NULL;
    node->next = cache->head;

    if (cache->head != NULL) {
        cache->head->prev = node;
    }
    else {
        cache->tail = node;
    }

    cache->head = node;
}

static void removeNode(LRUCache *cache, Node *node)
{
    if (node->prev != NULL) {
        node->prev->next = node->next;
    }
    else {
        cache->head = node->next;
    }

    if (node->next != NULL) {
        node->next->prev = node->prev;
    }
    else {
        cache->tail = node->prev;
    }

    node->prev = NULL;
    node->next = NULL;
}

static void moveToHead(LRUCache *cache, Node *node)
{
    if (cache->head == node) {
        return;
    }

    removeNode(cache, node);
    insertAtHead(cache, node);
}

static Node *removeTail(LRUCache *cache)
{
    Node *node = cache->tail;

    if (node == NULL) {
        return NULL;
    }

    removeNode(cache, node);

    return node;
}

LRUCache *createCache(int capacity)
{
    if (capacity < MIN_CAPACITY || capacity > MAX_CAPACITY) {
        return NULL;
    }

    LRUCache *cache = malloc(sizeof(LRUCache));

    if (cache == NULL) {
        return NULL;
    }

    cache->capacity = capacity;
    cache->size = 0;

    cache->head = NULL;
    cache->tail = NULL;

    cache->tableSize = (capacity * MAKE_DOUBLE) + MAKE_ODD;

    cache->hashTable = calloc((size_t)cache->tableSize, sizeof(HashEntry *));

    if (cache->hashTable == NULL) {
        free(cache);
        return NULL;
    }

    return cache;
}

const char *get(LRUCache *cache, int key)
{
    if (cache == NULL) {
        return NULL;
    }

    Node *node = hashSearch(cache, key);

    if (node == NULL) {
        return NULL;
    }

    moveToHead(cache, node);

    return node->data;
}

int put(LRUCache *cache, int key, const char *value)
{
    if (cache == NULL || value == NULL || value[0] == '\0') {
        return 0;
    }

    Node *existingNode = hashSearch(cache, key);

    if (existingNode != NULL) {

        size_t length = strlen(value);

        char *newData = malloc(length + 1);

        if (newData == NULL) {
            return 0;
        }

        memcpy(newData, value, length + 1);

        free(existingNode->data);

        existingNode->data = newData;

        moveToHead(cache, existingNode);

        return 1;
    }

    Node *newNode = malloc(sizeof(Node));

    if (newNode == NULL) {
        return 0;
    }

    size_t length = strlen(value);

    newNode->data = malloc(length + 1);

    if (newNode->data == NULL) {
        free(newNode);
        return 0;
    }

    memcpy(newNode->data, value, length + 1);

    newNode->key = key;
    newNode->prev = NULL;
    newNode->next = NULL;

    HashEntry *newEntry = malloc(sizeof(HashEntry));

    if (newEntry == NULL) {
        free(newNode->data);
        free(newNode);
        return 0;
    }

    newEntry->key = key;
    newEntry->node = newNode;

    int index = hashFunction(cache, key);

    if (cache->size == cache->capacity) {

        Node *lruNode = removeTail(cache);

        if (lruNode != NULL) {

            hashDelete(cache, lruNode->key);

            free(lruNode->data);
            free(lruNode);

            cache->size--;
        }
    }

    insertAtHead(cache, newNode);

    newEntry->next = cache->hashTable[index];

    cache->hashTable[index] = newEntry;

    cache->size++;

    return 1;
}

void destroyCache(LRUCache *cache)
{
    if (cache == NULL) {
        return;
    }

    Node *currentNode = cache->head;

    while (currentNode != NULL) {

        Node *nextNode = currentNode->next;

        free(currentNode->data);
        free(currentNode);

        currentNode = nextNode;
    }

    for (int index = 0; index < cache->tableSize; index++) {

        HashEntry *currentEntry = cache->hashTable[index];

        while (currentEntry != NULL) {

            HashEntry *nextEntry = currentEntry->next;

            free(currentEntry);

            currentEntry = nextEntry;
        }
    }

    free(cache->hashTable);
    free(cache);
}

static int parseInteger(const char *input, int *result)
{
    char *endPointer;

    errno = 0;

    long value = strtol(input, &endPointer, 10);

    if (input == endPointer || *endPointer != '\0' || errno == ERANGE || value < INT_MIN || value > INT_MAX) 
    {
        return 0;
    }

    *result = (int)value;

    return 1;
}

int main(void)
{
    LRUCache *cache = NULL;

    char input[INPUT_BUFFER_SIZE];

    while (1) {

        if (fgets(input, sizeof(input), stdin) == NULL) {
            break;
        }

        if (strchr(input, '\n') == NULL && !feof(stdin)) {

            int ch;

            while ((ch = getchar()) != '\n' && ch != EOF) { }

            printf("Error: Input line is too long.\n");
            continue;
        }

        char *tokens[MAX_TOKENS];

        int tokenCount = 0;

        char *token = strtok(input, " \t\r\n");

        while (token != NULL && tokenCount < MAX_TOKENS) {

            tokens[tokenCount++] = token;

            token = strtok(NULL, " \t\r\n");
        }

        if (tokenCount == 0) {
            continue;
        }

        if (token != NULL) {
            printf("Error: Too many arguments.\n");
            continue;
        }

        if (strcmp(tokens[0], "exit") == 0) {

            if (tokenCount != 1) {
                printf("Error: exit takes no arguments.\n");
                continue;
            }

            break;
        }

        if (strcmp(tokens[0], "createCache") == 0) {

            int capacity;

            if (tokenCount != 2) {
                printf("Error: Usage: createCache <capacity>\n");
                continue;
            }

            if (!parseInteger(tokens[1], &capacity) || capacity < MIN_CAPACITY || capacity > MAX_CAPACITY) {
                printf("Error: Capacity must be an integer between %d and %d.\n",MIN_CAPACITY ,MAX_CAPACITY);
                continue;
            }

            LRUCache *newCache = createCache(capacity);

            if (newCache == NULL) {
                printf("Error: Unable to create cache.\n");
                continue;
            }

            destroyCache(cache);

            cache = newCache;

            continue;
        }

        if (cache == NULL) {
            printf("Error: Please create a cache first.\n");
            continue;
        }

        if (strcmp(tokens[0], "put") == 0) {

            int key;

            if (tokenCount != 3) {
                printf("Error: Usage: put <key> <value>\n");
                continue;
            }

            if (!parseInteger(tokens[1], &key)) {
                printf("Error: Key must be a valid integer.\n");
                continue;
            }

            if (!put(cache, key, tokens[2])) {
                printf("Error: Unable to insert/update cache entry.\n");
                continue;
            }

            continue;
        }

        if (strcmp(tokens[0], "get") == 0) {

            int key;

            if (tokenCount != 2) {
                printf("Error: Usage: get <key>\n");
                continue;
            }

            if (!parseInteger(tokens[1], &key)) {
                printf("Error: Key must be a valid integer.\n");
                continue;
            }

            const char *result = get(cache, key);

            if (result == NULL) {
                printf("NULL\n");
            }
            else {
                printf("%s\n", result);
            }

            continue;
        }

        printf("Error: Unknown command '%s'.\n", tokens[0]);
    }

    destroyCache(cache);
    return 0;
}
