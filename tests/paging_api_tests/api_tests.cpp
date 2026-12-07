#include <gtest/gtest.h>
#include <vector>
#include <memory>
#include <future>

#include <paging_api.h>
#include <paging_status.h>

/**TEST EXECUTION
 * cmake --build build --target paging_api_tests
 * ctest --test-dir build -L "^api$" --output-on-failure
*/


using algorithmType = decltype(&runFIFO);

using SimulationOutputPtr = std::unique_ptr<
    SimulationOutput,
    decltype(&freeSimulationOutput)
>;

class PagingApiTest : public testing::Test{
protected:
    SimulationInput input = {0};
    SimulationOutput* output = nullptr;

    void SetUp() override{
        input.m_memoryFrames = 3;
    }

    void TearDown() override{
        freeSimulationOutput(output);
    }

};

class ParameterizedPagingApiTest : public PagingApiTest,
                        public testing::WithParamInterface<algorithmType>{
protected:
    algorithmType algorithm = nullptr;

    void SetUp() override{
        PagingApiTest::SetUp();

        algorithm = GetParam();
    }
    
};

class ErrorStatusTest : public ParameterizedPagingApiTest{

};

class BoundaryTest : public ParameterizedPagingApiTest{

};

class OutputDataTest : public ParameterizedPagingApiTest{
protected:
    const int queryLine[6] = {1, 2, 3, 1, 4, 1};

    void SetUp() override{
        ParameterizedPagingApiTest::SetUp();

        input.m_queryLine = queryLine;
        input.m_queryLineLength = 6;

        int status = algorithm(&input, &output);

        ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS);
        ASSERT_NE(output, nullptr);
        ASSERT_NE(output->m_iterationsHistory, nullptr);
    }
};

class MemoryManagementTest : public ParameterizedPagingApiTest{};

TEST_P(ErrorStatusTest, NullInputTest){

    int status = algorithm(nullptr, &output);

    EXPECT_EQ(status, PagingStatus::PAGING_NULL_POINTER);
    EXPECT_EQ(output, nullptr);
}

TEST_P(ErrorStatusTest, NullOutputTest){

    int status = algorithm(&input, nullptr);

    EXPECT_EQ(status, PagingStatus::PAGING_NULL_POINTER);
}

TEST_P(ErrorStatusTest, NullInitialPagesTest){
    input.m_initialPagesNumber = 2;
    input.m_initialPages = nullptr;

    int status = algorithm(&input, &output);

    EXPECT_EQ(status, PagingStatus::PAGING_NULL_POINTER);
    EXPECT_EQ(output, nullptr);
}

// Отсутствие массива запросов при ненулевой длине очереди
TEST_P(ErrorStatusTest, NullQueryLineTest){
    input.m_queryLine = nullptr;
    input.m_queryLineLength = 5;

    int status = algorithm(&input, &output);

    EXPECT_EQ(status, PagingStatus::PAGING_NULL_POINTER);
    EXPECT_EQ(output, nullptr);
}


// Нулевое количество кадров памяти
TEST_P(ErrorStatusTest, ZeroMemoryFramesTest){
    input.m_memoryFrames = 0;

    int status = algorithm(&input, &output);

    EXPECT_EQ(status, PagingStatus::PAGING_ZERO_MEMORY_FRAMES);
    EXPECT_EQ(output, nullptr);
}


// Превышение допустимого количества кадров памяти
TEST_P(ErrorStatusTest, MemoryLimitExceededTest){
    input.m_memoryFrames = 11;

    int status = algorithm(&input, &output);

    EXPECT_EQ(status, PagingStatus::PAGING_MEMORY_LIMIT_EXCEEDED);
    EXPECT_EQ(output, nullptr);
}


// Превышение допустимой длины очереди запросов
TEST_P(ErrorStatusTest, QueryLimitExceededTest){
    const int queryLine[31]{};

    input.m_queryLine = queryLine;
    input.m_queryLineLength = 31;

    int status = algorithm(&input, &output);

    EXPECT_EQ(status, PagingStatus::PAGING_QUERY_LIMIT_EXCEEDED);
    EXPECT_EQ(output, nullptr);
}


// Превышение вместимости памяти начальным состоянием
TEST_P(ErrorStatusTest, ExceededMemoryTest){
    const int initialPages[] = {1, 2, 3};

    input.m_initialPages = initialPages;
    input.m_initialPagesNumber = 3;
    input.m_memoryFrames = 2;

    int status = algorithm(&input, &output);

    EXPECT_EQ(status, PagingStatus::PAGING_EXCEEDED_MEMORY);
    EXPECT_EQ(output, nullptr);
}


// Наличие дубликатов в начальном состоянии памяти
TEST_P(ErrorStatusTest, DuplicatePagesTest){
    const int initialPages[] = {1, 1, 2};

    input.m_initialPages = initialPages;
    input.m_initialPagesNumber = 3;

    int status = algorithm(&input, &output);

    EXPECT_EQ(status, PagingStatus::PAGING_DUPLICATE_PAGES);
    EXPECT_EQ(output, nullptr);
}

TEST_P(BoundaryTest, EmptyInitialMemoryTest){
    const int queryLine[] = {1, 2, 3};

    input.m_queryLine = queryLine;
    input.m_queryLineLength = 3;

    int status = algorithm(&input, &output);

    ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS);
    ASSERT_NE(output, nullptr);
    ASSERT_EQ(output->m_iterationsHistoryLength, 4u);
    ASSERT_NE(output->m_iterationsHistory, nullptr);

    EXPECT_EQ(
        output->m_iterationsHistory[0].m_currentMemorySize,
        0u
    );

    EXPECT_EQ(
        output->m_iterationsHistory[0].m_currentMemoryState,
        nullptr
    );
}

TEST_P(BoundaryTest, EmptyQueryLineTest){
    const int initialPages[] = {1, 2};

    input.m_initialPages = initialPages;
    input.m_initialPagesNumber = 2;

    int status = algorithm(&input, &output);

    ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS);
    ASSERT_NE(output, nullptr);
    ASSERT_EQ(output->m_iterationsHistoryLength, 1u);
    ASSERT_NE(output->m_iterationsHistory, nullptr);

    const auto& finalState = output->m_iterationsHistory[0];

    ASSERT_EQ(finalState.m_currentMemorySize, 2u);
    ASSERT_NE(finalState.m_currentMemoryState, nullptr);

    EXPECT_EQ(finalState.m_currentMemoryState[0], 1);
    EXPECT_EQ(finalState.m_currentMemoryState[1], 2);
    EXPECT_FALSE(finalState.m_isPageFault);
}

TEST_P(BoundaryTest, EmptyInputArraysTest){
    int status = algorithm(&input, &output);

    ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS);
    ASSERT_NE(output, nullptr);
    ASSERT_EQ(output->m_iterationsHistoryLength, 1u);
    ASSERT_NE(output->m_iterationsHistory, nullptr);

    EXPECT_EQ(
        output->m_iterationsHistory[0].m_currentMemorySize,
        0u
    );

    EXPECT_EQ(
        output->m_iterationsHistory[0].m_currentMemoryState,
        nullptr
    );

    EXPECT_FALSE(output->m_iterationsHistory[0].m_isPageFault);
}

TEST_P(BoundaryTest, SingleMemoryFrameTest){
    const int queryLine[] = {1, 2, 3};

    input.m_memoryFrames = 1;
    input.m_queryLine = queryLine;
    input.m_queryLineLength = 3;

    int status = algorithm(&input, &output);

    ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS);
    ASSERT_NE(output, nullptr);
    ASSERT_EQ(output->m_iterationsHistoryLength, 4u);
    ASSERT_NE(output->m_iterationsHistory, nullptr);

    for(unsigned int i = 0; i < 4; ++i){
        EXPECT_LE(
            output->m_iterationsHistory[i].m_currentMemorySize,
            1u
        );
    }

    const auto& finalState = output->m_iterationsHistory[3];

    ASSERT_EQ(finalState.m_currentMemorySize, 1u);
    ASSERT_NE(finalState.m_currentMemoryState, nullptr);

    EXPECT_EQ(finalState.m_currentMemoryState[0], 3);
}

TEST_P(BoundaryTest, MaximumMemoryFramesTest){
    const int queryLine[] = {
        1, 2, 3, 4, 5,
        6, 7, 8, 9, 10
    };

    input.m_memoryFrames = 10;
    input.m_queryLine = queryLine;
    input.m_queryLineLength = 10;

    int status = algorithm(&input, &output);

    ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS);
    ASSERT_NE(output, nullptr);
    ASSERT_EQ(output->m_iterationsHistoryLength, 11u);
    ASSERT_NE(output->m_iterationsHistory, nullptr);

    const auto& finalState = output->m_iterationsHistory[10];

    ASSERT_EQ(finalState.m_currentMemorySize, 10u);
    ASSERT_NE(finalState.m_currentMemoryState, nullptr);

    for(unsigned int i = 0; i < 10; ++i){
        EXPECT_EQ(
            finalState.m_currentMemoryState[i],
            queryLine[i]
        );
    }
}

TEST_P(BoundaryTest, MaximumQueryLengthTest){
    int queryLine[30]{};

    for(int i = 0; i < 30; ++i){
        queryLine[i] = i + 1;
    }

    input.m_queryLine = queryLine;
    input.m_queryLineLength = 30;

    int status = algorithm(&input, &output);

    ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS);
    ASSERT_NE(output, nullptr);
    ASSERT_EQ(output->m_iterationsHistoryLength, 31u);
    ASSERT_NE(output->m_iterationsHistory, nullptr);

    for(unsigned int i = 0; i < 30; ++i){
        EXPECT_EQ(
            output->m_iterationsHistory[i].m_nextPage,
            queryLine[i]
        );
    }

    EXPECT_EQ(
        output->m_iterationsHistory[30].m_currentMemorySize,
        3u
    );
}

TEST_P(BoundaryTest, FullInitialMemoryTest){
    const int initialPages[] = {1, 2, 3};
    const int queryLine[] = {4};

    input.m_initialPages = initialPages;
    input.m_initialPagesNumber = 3;

    input.m_queryLine = queryLine;
    input.m_queryLineLength = 1;

    int status = algorithm(&input, &output);

    ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS);
    ASSERT_NE(output, nullptr);
    ASSERT_EQ(output->m_iterationsHistoryLength, 2u);
    ASSERT_NE(output->m_iterationsHistory, nullptr);

    EXPECT_EQ(
        output->m_iterationsHistory[0].m_currentMemorySize,
        3u
    );

    EXPECT_TRUE(
        output->m_iterationsHistory[0].m_isPageFault
    );

    EXPECT_EQ(
        output->m_iterationsHistory[1].m_currentMemorySize,
        3u
    );
}

    TEST_P(BoundaryTest, RepeatedQueryPagesTest){
    const int queryLine[] = {1, 1, 1, 1, 1};

    input.m_queryLine = queryLine;
    input.m_queryLineLength = 5;

    int status = algorithm(&input, &output);

    ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS);
    ASSERT_NE(output, nullptr);
    ASSERT_EQ(output->m_iterationsHistoryLength, 6u);
    ASSERT_NE(output->m_iterationsHistory, nullptr);

    EXPECT_TRUE(
        output->m_iterationsHistory[0].m_isPageFault
    );

    for(unsigned int i = 1; i < 5; ++i){
        EXPECT_FALSE(
            output->m_iterationsHistory[i].m_isPageFault
        );
    }

    const auto& finalState = output->m_iterationsHistory[5];

    ASSERT_EQ(finalState.m_currentMemorySize, 1u);
    ASSERT_NE(finalState.m_currentMemoryState, nullptr);

    EXPECT_EQ(finalState.m_currentMemoryState[0], 1);
}

TEST_P(OutputDataTest, HistoryLengthTest){
    EXPECT_EQ(
        output->m_iterationsHistoryLength,
        input.m_queryLineLength + 1
    );
}

TEST_P(OutputDataTest, IncomingPagesTest){
    ASSERT_EQ(output->m_iterationsHistoryLength, 7u);

    for(unsigned int i = 0; i < 6; ++i){
        EXPECT_EQ(
            output->m_iterationsHistory[i].m_nextPage,
            queryLine[i]
        ) << "Iteration: " << i;
    }
}

TEST_P(OutputDataTest, PageFaultFlagsTest){
    const bool expectedFIFO[] = {
        true, true, true, false, true, true, false
    };

    const bool expectedLRU[] = {
        true, true, true, false, true, false, false
    };

    const bool* expected =
        algorithm == &runFIFO ? expectedFIFO : expectedLRU;

    ASSERT_EQ(output->m_iterationsHistoryLength, 7u);

    for(unsigned int i = 0; i < 7; ++i){
        EXPECT_EQ(
            output->m_iterationsHistory[i].m_isPageFault,
            expected[i]
        ) << "Iteration: " << i;
    }
}

TEST_P(OutputDataTest, MemorySizeTest){
    const unsigned int expectedSizes[] = {
        0, 1, 2, 3, 3, 3, 3
    };

    ASSERT_EQ(output->m_iterationsHistoryLength, 7u);

    for(unsigned int i = 0; i < 7; ++i){
        EXPECT_EQ(
            output->m_iterationsHistory[i].m_currentMemorySize,
            expectedSizes[i]
        ) << "Iteration: " << i;

        EXPECT_LE(
            output->m_iterationsHistory[i].m_currentMemorySize,
            input.m_memoryFrames
        ) << "Iteration: " << i;
    }
}

TEST_P(OutputDataTest, MemoryStateTest){
    const std::vector<std::vector<int>> expectedFIFO = {
        {},
        {1},
        {1, 2},
        {1, 2, 3},
        {1, 2, 3},
        {4, 2, 3},
        {4, 1, 3}
    };

    const std::vector<std::vector<int>> expectedLRU = {
        {},
        {1},
        {1, 2},
        {1, 2, 3},
        {2, 3, 1},
        {3, 1, 4},
        {3, 4, 1}
    };

    const auto& expected =
        algorithm == &runFIFO ? expectedFIFO : expectedLRU;

    ASSERT_EQ(
        output->m_iterationsHistoryLength,
        expected.size()
    );

    for(std::size_t i = 0; i < expected.size(); ++i){

        const auto& iteration =
            output->m_iterationsHistory[i];

        ASSERT_EQ(
            iteration.m_currentMemorySize,
            expected[i].size()
        ) << "Iteration: " << i;

        if(expected[i].empty()){
            EXPECT_EQ(iteration.m_currentMemoryState, nullptr);
            continue;
        }

        ASSERT_NE(iteration.m_currentMemoryState, nullptr);

        for(std::size_t j = 0; j < expected[i].size(); ++j){
            EXPECT_EQ(
                iteration.m_currentMemoryState[j],
                expected[i][j]
            ) << "Iteration: " << i
              << ", Page index: " << j;
        }
    }
}

TEST_P(OutputDataTest, FinalHistoryRecordTest){
    ASSERT_EQ(output->m_iterationsHistoryLength, 7u);

    const auto& finalState =
        output->m_iterationsHistory[6];

    EXPECT_EQ(finalState.m_nextPage, 0);
    EXPECT_FALSE(finalState.m_isPageFault);

    ASSERT_EQ(finalState.m_currentMemorySize, 3u);
    ASSERT_NE(finalState.m_currentMemoryState, nullptr);

    const int expectedFIFO[] = {4, 1, 3};
    const int expectedLRU[] = {3, 4, 1};

    const int* expected =
        algorithm == &runFIFO ? expectedFIFO : expectedLRU;

    for(unsigned int i = 0; i < 3; ++i){
        EXPECT_EQ(
            finalState.m_currentMemoryState[i],
            expected[i]
        );
    }
}

TEST_P(MemoryManagementTest, FreeNullPointerTest){
    EXPECT_NO_THROW(
        freeSimulationOutput(nullptr)
    );
}

TEST_P(MemoryManagementTest, RepeatedSimulationTest){
    const int queryLine[] = {1, 2, 3, 1, 4};

    input.m_queryLine = queryLine;
    input.m_queryLineLength = 5;

    for(unsigned int i = 0; i < 100; ++i){

        int status = algorithm(&input, &output);

        ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS)
            << "Simulation: " << i;

        ASSERT_NE(output, nullptr);
        ASSERT_NE(output->m_iterationsHistory, nullptr);
        ASSERT_EQ(output->m_iterationsHistoryLength, 6u);

        freeSimulationOutput(output);
        output = nullptr;
    }
}

TEST_P(MemoryManagementTest, IndependentResultsTest){
    const int firstQuery[] = {1, 2};
    const int secondQuery[] = {8, 9};

    input.m_queryLine = firstQuery;
    input.m_queryLineLength = 2;

    int firstStatus = algorithm(&input, &output);

    ASSERT_EQ(firstStatus, PagingStatus::PAGING_SUCCESS);
    ASSERT_NE(output, nullptr);

    // Второй вызов с другими входными данными
    input.m_queryLine = secondQuery;

    SimulationOutput* secondRawOutput = nullptr;

    int secondStatus = algorithm(
        &input,
        &secondRawOutput
    );

    // Исключаем повторное владение одним указателем
    ASSERT_NE(secondRawOutput, output);

    SimulationOutputPtr secondOutput(
        secondRawOutput,
        &freeSimulationOutput
    );

    ASSERT_EQ(secondStatus, PagingStatus::PAGING_SUCCESS);
    ASSERT_NE(secondOutput, nullptr);

    // Проверка независимости массивов истории
    ASSERT_NE(output->m_iterationsHistory, nullptr);
    ASSERT_NE(secondOutput->m_iterationsHistory, nullptr);

    ASSERT_NE(
        output->m_iterationsHistory,
        secondOutput->m_iterationsHistory
    );

    ASSERT_EQ(output->m_iterationsHistoryLength, 3u);
    ASSERT_EQ(secondOutput->m_iterationsHistoryLength, 3u);

    const auto& firstFinal =
        output->m_iterationsHistory[2];

    const auto& secondFinal =
        secondOutput->m_iterationsHistory[2];

    ASSERT_EQ(firstFinal.m_currentMemorySize, 2u);
    ASSERT_EQ(secondFinal.m_currentMemorySize, 2u);

    ASSERT_NE(firstFinal.m_currentMemoryState, nullptr);
    ASSERT_NE(secondFinal.m_currentMemoryState, nullptr);

    ASSERT_NE(
        firstFinal.m_currentMemoryState,
        secondFinal.m_currentMemoryState
    );

    EXPECT_EQ(firstFinal.m_currentMemoryState[0], 1);
    EXPECT_EQ(firstFinal.m_currentMemoryState[1], 2);

    EXPECT_EQ(secondFinal.m_currentMemoryState[0], 8);
    EXPECT_EQ(secondFinal.m_currentMemoryState[1], 9);

    // Освобождаем второй результат
    secondOutput.reset();

    // Первый результат должен оставаться доступным
    EXPECT_EQ(firstFinal.m_currentMemoryState[0], 1);
    EXPECT_EQ(firstFinal.m_currentMemoryState[1], 2);
}

TEST_P(MemoryManagementTest, InputDataUnchangedTest){
    int initialPages[] = {1, 2, 3};
    int queryLine[] = {4, 1, 5, 2};

    input.m_initialPages = initialPages;
    input.m_initialPagesNumber = 3;

    input.m_queryLine = queryLine;
    input.m_queryLineLength = 4;

    int status = algorithm(&input, &output);

    ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS);
    ASSERT_NE(output, nullptr);

    // Проверка массива начальных страниц
    EXPECT_EQ(initialPages[0], 1);
    EXPECT_EQ(initialPages[1], 2);
    EXPECT_EQ(initialPages[2], 3);

    // Проверка массива запросов
    EXPECT_EQ(queryLine[0], 4);
    EXPECT_EQ(queryLine[1], 1);
    EXPECT_EQ(queryLine[2], 5);
    EXPECT_EQ(queryLine[3], 2);

    // Проверка входной структуры
    EXPECT_EQ(input.m_initialPages, initialPages);
    EXPECT_EQ(input.m_initialPagesNumber, 3u);

    EXPECT_EQ(input.m_queryLine, queryLine);
    EXPECT_EQ(input.m_queryLineLength, 4u);

    EXPECT_EQ(input.m_memoryFrames, 3u);
}

TEST_P(MemoryManagementTest, OutputLifetimeTest){

    {
        int initialPages[] = {1};
        int queryLine[] = {2, 3};

        SimulationInput localInput{};

        localInput.m_memoryFrames = 3;

        localInput.m_initialPages = initialPages;
        localInput.m_initialPagesNumber = 1;

        localInput.m_queryLine = queryLine;
        localInput.m_queryLineLength = 2;

        int status = algorithm(&localInput, &output);

        ASSERT_EQ(status, PagingStatus::PAGING_SUCCESS);
        ASSERT_NE(output, nullptr);

        // Изменяем исходные данные после моделирования
        initialPages[0] = 100;
        queryLine[0] = 200;
        queryLine[1] = 300;
    }

    // Входная структура и массивы уже уничтожены

    ASSERT_NE(output->m_iterationsHistory, nullptr);
    ASSERT_EQ(output->m_iterationsHistoryLength, 3u);

    const auto& initialState =
        output->m_iterationsHistory[0];

    ASSERT_EQ(initialState.m_currentMemorySize, 1u);
    ASSERT_NE(initialState.m_currentMemoryState, nullptr);

    EXPECT_EQ(initialState.m_currentMemoryState[0], 1);

    EXPECT_EQ(output->m_iterationsHistory[0].m_nextPage, 2);
    EXPECT_EQ(output->m_iterationsHistory[1].m_nextPage, 3);

    const auto& finalState =
        output->m_iterationsHistory[2];

    ASSERT_EQ(finalState.m_currentMemorySize, 3u);
    ASSERT_NE(finalState.m_currentMemoryState, nullptr);

    EXPECT_EQ(finalState.m_currentMemoryState[0], 1);
    EXPECT_EQ(finalState.m_currentMemoryState[1], 2);
    EXPECT_EQ(finalState.m_currentMemoryState[2], 3);
}

TEST_P(MemoryManagementTest, ConcurrentExecutionTest){

    auto worker = [](algorithmType function, int page){

        for(unsigned int i = 0; i < 100; ++i){

            const int queryLine[] = {
                page,
                page + 1,
                page + 1
            };

            SimulationInput localInput{};

            localInput.m_memoryFrames = 1;
            localInput.m_queryLine = queryLine;
            localInput.m_queryLineLength = 3;

            SimulationOutput* rawOutput = nullptr;

            int status = function(
                &localInput,
                &rawOutput
            );

            SimulationOutputPtr result(
                rawOutput,
                &freeSimulationOutput
            );

            if(status != PagingStatus::PAGING_SUCCESS ||
               result == nullptr){
                return false;
            }

            if(result->m_iterationsHistoryLength != 4 ||
               result->m_iterationsHistory == nullptr){
                return false;
            }

            const auto& finalState =
                result->m_iterationsHistory[3];

            if(finalState.m_currentMemorySize != 1 ||
               finalState.m_currentMemoryState == nullptr){
                return false;
            }

            if(finalState.m_currentMemoryState[0] != page + 1){
                return false;
            }

            if(!result->m_iterationsHistory[0].m_isPageFault ||
               !result->m_iterationsHistory[1].m_isPageFault ||
                result->m_iterationsHistory[2].m_isPageFault){
                return false;
            }
        }

        return true;
    };

    algorithmType otherAlgorithm =
        algorithm == &runFIFO ? &runLRU : &runFIFO;

    auto first = std::async(
        std::launch::async,
        worker,
        algorithm,
        10
    );

    auto second = std::async(
        std::launch::async,
        worker,
        algorithm,
        20
    );

    auto third = std::async(
        std::launch::async,
        worker,
        otherAlgorithm,
        30
    );

    EXPECT_TRUE(first.get());
    EXPECT_TRUE(second.get());
    EXPECT_TRUE(third.get());
}



INSTANTIATE_TEST_SUITE_P(AlgorithmParameterized,
                         ErrorStatusTest,
                         testing::Values(&runFIFO, &runLRU)      

);

INSTANTIATE_TEST_SUITE_P(
    AlgorithmParameterized,
    BoundaryTest,
    testing::Values(&runFIFO, &runLRU)
);

INSTANTIATE_TEST_SUITE_P(
    AlgorithmParameterized,
    OutputDataTest,
    testing::Values(&runFIFO, &runLRU),
    [](const testing::TestParamInfo<algorithmType>& info){
        return info.param == &runFIFO ? "FIFO" : "LRU";
    }
);

INSTANTIATE_TEST_SUITE_P(
    AlgorithmParameterized,
    MemoryManagementTest,
    testing::Values(&runFIFO, &runLRU),
    [](const testing::TestParamInfo<algorithmType>& info){
        return info.param == &runFIFO ? "FIFO" : "LRU";
    }
);