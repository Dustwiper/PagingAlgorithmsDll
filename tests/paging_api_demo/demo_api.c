#include <paging_api.h>
#include <stdio.h>
#include <stdlib.h>

void printResult(SimulationOutput** res){
    for (unsigned int i = 0; i < (*res)->m_iterationsHistoryLength; ++i){
        const IterationOutput iteration = (*res)->m_iterationsHistory[i];
        printf("Next Page: %d Page faut: %d  Memory: ", 
                                            iteration.m_nextPage, 
                                            iteration.m_isPageFault);

        for(unsigned int j = 0; j < iteration.m_currentMemorySize; ++j){
            int memoryState = iteration.m_currentMemoryState[j];
            printf("%d ", memoryState);
        }
        puts("\n");
    }

}

int main(){

    int queryQueue[5] = {1, 2, 3, 1, 4};

    SimulationInput input = {0};
    SimulationOutput* output = NULL;

    input.m_queryLine = queryQueue;
    input.m_queryLineLength = 5;
    input.m_memoryFrames = 3;
    input.m_initialPagesNumber = 0;

    int status = runLRU(&input, &output);

    printf("Status: %d\n", status);
    printf("History length: %d\n", output->m_iterationsHistoryLength);

    printResult(&output);

    freeSimulationOutput(output);

    return EXIT_SUCCESS;

}
