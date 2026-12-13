package main

import (
	"fmt"

	"github.com/Dustwiper/PagingAlgorithmsDll/server/internal/paging"
)

func main() {
	input := paging.SimulationInput{
		InitialPages: []int{1, 2},
		QueryLine:    []int{1, 2, 3, 1, 4, 1},
		MemoryFrames: 3,
	}

	fifoOutput, err := paging.RunFIFO(input)
	if err != nil {
		fmt.Println(err)
		return
	}

	lruOutput, err := paging.RunLRU(input)
	if err != nil {
		fmt.Println(err)
		return
	}

	fmt.Println("FIFO:", fifoOutput)
	fmt.Println("LRU:", lruOutput)
}
