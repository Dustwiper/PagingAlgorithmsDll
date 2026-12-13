package main

import (
	"fmt"

	"github.com/Dustwiper/PagingAlgorithmsDll/server/internal/paging"
	"github.com/Dustwiper/PagingAlgorithmsDll/server/internal/service"
)

func main() {
	input := paging.SimulationInput{
		InitialPages: []int{1, 2},
		QueryLine:    []int{1, 2, 3, 1, 4, 1},
		MemoryFrames: 3,
	}

	var result service.SimulationResult = service.Simulate(input)

	if result.FIFO.Err == nil {
		fmt.Println("FIFO: ", result.FIFO.Output)
	} else {
		fmt.Println(result.FIFO.Err)
	}

	if result.LRU.Err == nil {
		fmt.Println("LRU: ", result.LRU.Output)
	} else {
		fmt.Println(result.LRU.Err)
	}
}
