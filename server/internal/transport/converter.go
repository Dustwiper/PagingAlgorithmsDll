package transport

import (
	"errors"

	"github.com/Dustwiper/PagingAlgorithmsDll/server/internal/paging"
	"github.com/Dustwiper/PagingAlgorithmsDll/server/internal/service"
)

func convertErrorToResponse(err error) *ErrorResponse {
	if err == nil {
		return nil
	}

	var code string
	message := err.Error()

	switch {
	case errors.Is(err, paging.ErrNullPointer):
		code = "NULL_POINTER"

	case errors.Is(err, paging.ErrZeroMemoryFrames):
		code = "ZERO_MEMORY_FRAMES"

	case errors.Is(err, paging.ErrMemoryLimitExceeded):
		code = "MEMORY_LIMIT_EXCEEDED"

	case errors.Is(err, paging.ErrQueryLimitExceeded):
		code = "QUERY_LIMIT_EXCEEDED"

	case errors.Is(err, paging.ErrExceededMemory):
		code = "EXCEEDED_MEMORY"

	case errors.Is(err, paging.ErrDuplicatePages):
		code = "DUPLICATE_PAGES"

	case errors.Is(err, paging.ErrAllocation):
		code = "ALLOCATION_ERROR"

	case errors.Is(err, paging.ErrPageOutOfRange):
		code = "PAGE_OUT_OF_RANGE"

	case errors.Is(err, paging.ErrInternal):
		code = "INTERNAL_ERROR"
		message = "internal library error"

	default:
		code = "INTERNAL_ERROR"
		message = "internal server error"
	}

	return &ErrorResponse{
		Code:    code,
		Message: message,
	}
}

func convertAlgorithmToResponse(result service.AlgorithmResult) AlgorithmResponse {
	if result.Err == nil {
		return AlgorithmResponse{
			Output: &result.Output,
		}
	}
	return AlgorithmResponse{
		Error: convertErrorToResponse(result.Err),
	}
}

func convertSimulationToResponse(
	result service.SimulationResult,
) SimulationResponse {
	return SimulationResponse{
		FIFO: convertAlgorithmToResponse(result.FIFO),
		LRU:  convertAlgorithmToResponse(result.LRU),
	}
}
