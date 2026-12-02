
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>

#define MIN_MATRIX_SIZE 2
#define MAX_MATRIX_SIZE 10
#define MAX_INTENSITY 255
#define INPUT_BUFFER_SIZE 128

static void freeMatrix(int ***matrix, int matrixSize)
{
    if (matrix == NULL)
    {
        return;
    }

    for (int rowIndex = 0; rowIndex < matrixSize; rowIndex++)
    {
        int **row = *(matrix + rowIndex);

        if (row != NULL)
        {
            for (int columnIndex = 0; columnIndex < matrixSize; columnIndex++)
            {
                free(*(row + columnIndex));
            }

            free(row);
        }
    }

    free(matrix);
}

static int ***allocateMatrix(int matrixSize)
{
    int ***matrix = malloc(matrixSize * sizeof(int **));

    if (matrix == NULL)
    {
        return NULL;
    }

    for (int rowIndex = 0; rowIndex < matrixSize; rowIndex++)
    {
        *(matrix + rowIndex) = NULL;
    }

    for (int rowIndex = 0; rowIndex < matrixSize; rowIndex++)
    {
        *(matrix + rowIndex) = malloc(matrixSize * sizeof(int *));

        if (*(matrix + rowIndex) == NULL)
        {
            freeMatrix(matrix, matrixSize);
            return NULL;
        }

        int **row = *(matrix + rowIndex);

        for (int columnIndex = 0; columnIndex < matrixSize; columnIndex++)
        {
            *(row + columnIndex) = NULL;
        }

        for (int columnIndex = 0; columnIndex < matrixSize; columnIndex++)
        {
            *(row + columnIndex) = malloc(sizeof(int));

            if (*(row + columnIndex) == NULL)
            {
                freeMatrix(matrix, matrixSize);
                return NULL;
            }
        }
    }

    return matrix;
}

static void generateMatrix(int matrixSize, int ***matrix)
{
    for (int rowIndex = 0; rowIndex < matrixSize; rowIndex++)
    {
        int **row = *(matrix + rowIndex);

        for (int columnIndex = 0; columnIndex < matrixSize; columnIndex++)
        {
            int *cell = *(row + columnIndex);

            *cell = rand() % (MAX_INTENSITY + 1);
        }
    }
}

static void displayMatrix(int matrixSize, int ***matrix)
{
    for (int rowIndex = 0; rowIndex < matrixSize; rowIndex++)
    {
        int **row = *(matrix + rowIndex);

        for (int columnIndex = 0; columnIndex < matrixSize; columnIndex++)
        {
            int *cell = *(row + columnIndex);

            printf("%3d ", *cell);
        }

        printf("\n");
    }
}

static void rotateMatrix(int matrixSize, int ***matrix)
{
    for (int rowIndex = 0; rowIndex < matrixSize; rowIndex++)
    {
        int **row = *(matrix + rowIndex);

        for (int columnIndex = rowIndex + 1;
             columnIndex < matrixSize;
             columnIndex++)
        {
            int **otherRow = *(matrix + columnIndex);

            int **firstCell = row + columnIndex;
            int **secondCell = otherRow + rowIndex;

            int *temporaryCell = *firstCell;
            *firstCell = *secondCell;
            *secondCell = temporaryCell;
        }
    }

    for (int rowIndex = 0; rowIndex < matrixSize; rowIndex++)
    {
        int **row = *(matrix + rowIndex);

        int **leftCell = row;
        int **rightCell = row + matrixSize - 1;

        while (leftCell < rightCell)
        {
            int *temporaryCell = *leftCell;
            *leftCell = *rightCell;
            *rightCell = temporaryCell;

            leftCell++;
            rightCell--;
        }
    }
}

static void loadRow(int matrixSize, int ***matrix,
                    int rowIndex, int *buffer)
{
    int **sourceRow = *(matrix + rowIndex);

    for (int columnIndex = 0; columnIndex < matrixSize; columnIndex++)
    {
        int *cell = *(sourceRow + columnIndex);

        *(buffer + columnIndex) = *cell;
    }
}

static int calculateNeighborSum(int matrixSize, int ***matrix,
                                int rowIndex, int columnIndex,
                                int *previousRow, int *currentRow,
                                int *neighborCount)
{
    int neighborSum = 0;

    for (int rowOffset = -1; rowOffset <= 1; rowOffset++)
    {
        int neighborRow = rowIndex + rowOffset;

        if (neighborRow < 0 || neighborRow >= matrixSize)
        {
            continue;
        }

        for (int columnOffset = -1; columnOffset <= 1; columnOffset++)
        {
            int neighborColumn = columnIndex + columnOffset;

            if (neighborColumn < 0 || neighborColumn >= matrixSize)
            {
                continue;
            }

            int neighborValue;

            if (neighborRow == rowIndex - 1)
            {
                neighborValue = *(previousRow + neighborColumn);
            }
            else if (neighborRow == rowIndex)
            {
                neighborValue = *(currentRow + neighborColumn);
            }
            else
            {
                int **nextRow = *(matrix + neighborRow);
                int *cell = *(nextRow + neighborColumn);

                neighborValue = *cell;
            }

            neighborSum += neighborValue;
            (*neighborCount)++;
        }
    }

    return neighborSum;
}

static bool smoothMatrix(int matrixSize, int ***matrix)
{
    int *previousRow = malloc(matrixSize * sizeof(int));
    int *currentRow = malloc(matrixSize * sizeof(int));

    if (previousRow == NULL || currentRow == NULL)
    {
        free(previousRow);
        free(currentRow);

        return false;
    }

    loadRow(matrixSize, matrix, 0, currentRow);

    for (int rowIndex = 0; rowIndex < matrixSize; rowIndex++)
    {
        int **outputRow = *(matrix + rowIndex);

        for (int columnIndex = 0; columnIndex < matrixSize; columnIndex++)
        {
            int neighborCount = 0;

            int neighborSum = calculateNeighborSum(
                matrixSize,
                matrix,
                rowIndex,
                columnIndex,
                previousRow,
                currentRow,
                &neighborCount
            );

            int *outputCell = *(outputRow + columnIndex);

            *outputCell = neighborSum / neighborCount;
        }

        if (rowIndex + 1 < matrixSize)
        {
            int *temporaryRow = previousRow;
            previousRow = currentRow;
            currentRow = temporaryRow;

            loadRow(matrixSize, matrix, rowIndex + 1, currentRow);
        }
    }

    free(previousRow);
    free(currentRow);

    return true;
}

static bool readMatrixSize(int *matrixSize)
{
    char line[INPUT_BUFFER_SIZE];
    char *endptr;
    long number;

    while (1)
    {
        printf("Enter matrix size (%d-%d): ",
               MIN_MATRIX_SIZE, MAX_MATRIX_SIZE);

        if (fgets(line, sizeof(line), stdin) == NULL)
        {
            return false;
        }

        char *newline = strchr(line, '\n');

        if (newline != NULL)
        {
            *newline = '\0';
        }
        else
        {
            /*
             * Check whether the input continues beyond the buffer.
             * Discard the remaining characters only when the line
             * is too long.
             */
            int ch = getchar();

            if (ch != '\n' && ch != EOF)
            {
                while (ch != '\n' && ch != EOF)
                {
                    ch = getchar();
                }

                printf("Input line is too long! Try again.\n");
                continue;
            }
        }

        errno = 0;
        number = strtol(line, &endptr, 10);

        if (endptr == line)
        {
            printf("Invalid input! Enter an integer.\n");
            continue;
        }

        while (isspace((unsigned char)*endptr))
        {
            endptr++;
        }

        if (*endptr != '\0')
        {
            printf("Invalid input! Enter only an integer.\n");
            continue;
        }

        if (errno == ERANGE ||
            number < INT_MIN || number > INT_MAX)
        {
            printf("Number is outside the valid int range!\n");
            continue;
        }

        if (number < MIN_MATRIX_SIZE || number > MAX_MATRIX_SIZE)
        {
            printf("Invalid matrix size! Enter a value between %d and %d.\n",
                   MIN_MATRIX_SIZE, MAX_MATRIX_SIZE);
            continue;
        }

        *matrixSize = (int)number;

        return true;
    }
}

int main(void)
{
    int matrixSize = 0;

    if (!readMatrixSize(&matrixSize))
    {
        printf("\nInput ended before matrix size was entered.\n");
        return 1;
    }

    int ***matrix = allocateMatrix(matrixSize);

    if (matrix == NULL)
    {
        printf("Memory allocation for matrix failed!\n");
        return 1;
    }

    srand((unsigned int)time(NULL));

    generateMatrix(matrixSize, matrix);

    printf("\nOriginal Randomly Generated Matrix:\n");
    displayMatrix(matrixSize, matrix);

    rotateMatrix(matrixSize, matrix);

    printf("\nMatrix after 90-degree Clockwise Rotation:\n");
    displayMatrix(matrixSize, matrix);

    if (!smoothMatrix(matrixSize, matrix))
    {
        printf("Memory allocation for smoothing buffers failed!\n");

        freeMatrix(matrix, matrixSize);

        return 1;
    }

    printf("\nMatrix after Applying 3x3 Smoothing Filter:\n");
    displayMatrix(matrixSize, matrix);

    freeMatrix(matrix, matrixSize);

    return 0;
}
