#include <gtest/gtest.h>

#include <paging_api.h>
#include <paging_status.h>

/**TEST EXECUTION
 * cmake --build build --target paging_api_tests
 * ctest --test-dir build -L "^api$" --output-on-failure
*/


using algorithmType = decltype(&runFIFO);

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

class ErrorStatusTest : public PagingApiTest,
                        public testing::WithParamInterface<algorithmType>{
protected:
    algorithmType algorithm = nullptr;

    void SetUp() override{
        PagingApiTest::SetUp();

        algorithm = GetParam();
    }
    

};

INSTANTIATE_TEST_SUITE_P(AlgorithmParameterized,
                         ErrorStatusTest,
                         testing::Values(&runFIFO, &runLRU)      

);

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
