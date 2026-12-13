package paging

/*
#cgo CFLAGS: -I${SRCDIR}/../../../dll_api/api_headers
#cgo LDFLAGS: -L${SRCDIR}/../../../build -lPaging_Algorithm_lib

#include <stdlib.h>
#include "paging_api.h"
*/
import "C"
import (
	"fmt"
	"unsafe"
)

type algorithm uint8

const (
	algorithmFIFO algorithm = iota
	algorithmLRU
)

func CheckBinding() {
	var input C.SimulationInput
	var output *C.SimulationOutput

	queryLine := []int{1, 2, 3, 1, 4, 1}
	initialPages := []int{1, 1}

	initialPagesPointer := convertToCArray(initialPages)
	defer C.free(unsafe.Pointer(initialPagesPointer))

	queryPointer := convertToCArray(queryLine)
	defer C.free(unsafe.Pointer(queryPointer))

	input.m_initialPages = initialPagesPointer
	input.m_initialPagesNumber = C.uint(len(initialPages))

	input.m_queryLine = queryPointer
	input.m_queryLineLength = C.uint(len(queryLine))

	input.m_memoryFrames = 2

	status := C.runFIFO(&input, &output)

	if err := convertStatusToError(status); err != nil {
		fmt.Println("Simulation error:", err)
		return
	}

	if output == nil {
		fmt.Println("Simulation error:", ErrInternal)
		return
	}

	defer C.freeSimulationOutput(output)
}

func convertToCArray(values []int) *C.int {

	if len(values) == 0 {
		return nil
	}

	valuesSize := C.size_t(len(values)) * C.sizeof_int

	valuesMemory := C.malloc(valuesSize)

	valuesPointer := (*C.int)(valuesMemory)

	cValuesArray := unsafe.Slice(valuesPointer, len(values))

	for i, page := range values {
		cValuesArray[i] = C.int(page)
	}

	return valuesPointer
}

func convertToGoArray(values *C.int, size C.uint) []int {
	if size == 0 {
		return []int{}
	}

	cValues := unsafe.Slice(values, int(size))
	goValues := make([]int, int(size))

	for i, value := range cValues {
		goValues[i] = int(value)
	}

	return goValues
}

func convertToGoOutput(output *C.SimulationOutput) SimulationOutput {
	cHistory := unsafe.Slice(
		output.m_iterationsHistory,
		int(output.m_iterationsHistoryLength),
	)

	goHistory := make([]IterationOutput, len(cHistory))

	for i, iteration := range cHistory {
		goHistory[i] = IterationOutput{
			CurrentMemoryState: convertToGoArray(
				iteration.m_currentMemoryState,
				iteration.m_currentMemorySize,
			),
			NextPage:    int(iteration.m_nextPage),
			IsPageFault: bool(iteration.m_isPageFault),
		}
	}

	return SimulationOutput{
		IterationsHistory: goHistory,
	}
}

func convertStatusToError(status C.int) error {
	switch status {
	case C.PAGING_SUCCESS:
		return nil

	case C.PAGING_NULL_POINTER:
		return ErrNullPointer

	case C.PAGING_ZERO_MEMORY_FRAMES:
		return ErrZeroMemoryFrames

	case C.PAGING_MEMORY_LIMIT_EXCEEDED:
		return ErrMemoryLimitExceeded

	case C.PAGING_QUERY_LIMIT_EXCEEDED:
		return ErrQueryLimitExceeded

	case C.PAGING_EXCEEDED_MEMORY:
		return ErrExceededMemory

	case C.PAGING_DUPLICATE_PAGES:
		return ErrDuplicatePages

	case C.PAGING_ALLOCATION_ERROR:
		return ErrAllocation

	case C.PAGING_INTERNAL_ERROR:
		return ErrInternal

	default:
		return fmt.Errorf("unknown paging status: %d", status)
	}
}

func validateInput(input SimulationInput) error {
	if input.MemoryFrames == 0 {
		return ErrZeroMemoryFrames
	}

	if input.MemoryFrames > 10 {
		return ErrMemoryLimitExceeded
	}

	if len(input.QueryLine) > 30 {
		return ErrQueryLimitExceeded
	}

	if uint(len(input.InitialPages)) > input.MemoryFrames {
		return ErrExceededMemory
	}

	for _, page := range input.InitialPages {
		if int(C.int(page)) != page {
			return ErrPageOutOfRange
		}
	}

	for _, page := range input.QueryLine {
		if int(C.int(page)) != page {
			return ErrPageOutOfRange
		}
	}

	return nil
}

func runSimulation(
	input SimulationInput,
	selectedAlgorithm algorithm,
) (SimulationOutput, error) {

	if err := validateInput(input); err != nil {
		return SimulationOutput{}, err
	}

	// Преобразование входных массивов.
	initialPagesPointer := convertToCArray(input.InitialPages)
	defer C.free(unsafe.Pointer(initialPagesPointer))

	queryLinePointer := convertToCArray(input.QueryLine)
	defer C.free(unsafe.Pointer(queryLinePointer))

	// Формирование входной структуры C.
	cInput := C.SimulationInput{
		m_initialPages:       initialPagesPointer,
		m_initialPagesNumber: C.uint(len(input.InitialPages)),
		m_queryLine:          queryLinePointer,
		m_queryLineLength:    C.uint(len(input.QueryLine)),
		m_memoryFrames:       C.uint(input.MemoryFrames),
	}

	var cOutput *C.SimulationOutput
	var status C.int

	// Выбор алгоритма моделирования.
	switch selectedAlgorithm {
	case algorithmFIFO:
		status = C.runFIFO(&cInput, &cOutput)

	case algorithmLRU:
		status = C.runLRU(&cInput, &cOutput)

	default:
		return SimulationOutput{}, ErrInternal
	}

	// Регистрация освобождения выходных данных.
	if cOutput != nil {
		defer C.freeSimulationOutput(cOutput)
	}

	// Обработка статуса выполнения.
	if err := convertStatusToError(status); err != nil {
		return SimulationOutput{}, err
	}

	if cOutput == nil {
		return SimulationOutput{}, ErrInternal
	}

	// Преобразование результата в структуры Go.
	goOutput := convertToGoOutput(cOutput)

	return goOutput, nil
}

func RunFIFO(input SimulationInput) (SimulationOutput, error) {
	return runSimulation(input, algorithmFIFO)
}

// RunLRU simulates the LRU page replacement algorithm.
func RunLRU(input SimulationInput) (SimulationOutput, error) {
	return runSimulation(input, algorithmLRU)
}
