package transport

import (
	"github.com/Dustwiper/PagingAlgorithmsDll/server/internal/paging"
)

type ErrorResponse struct {
	Code    string `json:"code"`
	Message string `json:"message"`
}

type AlgorithmResponse struct {
	Output *paging.SimulationOutput `json:"output"`
	Error  *ErrorResponse           `json:"error"`
}

type SimulationResponse struct {
	FIFO AlgorithmResponse `json:"fifo"`
	LRU  AlgorithmResponse `json:"lru"`
}
