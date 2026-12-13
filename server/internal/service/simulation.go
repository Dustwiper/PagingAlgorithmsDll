package service

import (
	"sync"

	"github.com/Dustwiper/PagingAlgorithmsDll/server/internal/paging"
)

type AlgorithmResult struct {
	Output paging.SimulationOutput
	Err    error
}

type SimulationResult struct {
	FIFO AlgorithmResult `json:"fifo"`
	LRU  AlgorithmResult `json:"lru"`
}

func Simulate(input paging.SimulationInput) SimulationResult {

	var result SimulationResult

	var wg sync.WaitGroup

	wg.Go(func() {
		result.FIFO.Output, result.FIFO.Err = paging.RunFIFO(input)
	})

	wg.Go(func() {
		result.LRU.Output, result.LRU.Err = paging.RunLRU(input)
	})

	wg.Wait()

	return result
}
