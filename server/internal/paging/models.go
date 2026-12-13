package paging

type IterationOutput struct {
	CurrentMemoryState []int `json:"currentMemoryState"`
	NextPage           int   `json:"nextPage"`
	IsPageFault        bool  `json:"isPageFault"`
}

type SimulationOutput struct {
	IterationsHistory []IterationOutput `json:"iterationsHistory"`
}

type SimulationInput struct {
	InitialPages []int `json:"initialPages"`
	QueryLine    []int `json:"queryLine"`
	MemoryFrames uint  `json:"memoryFrames"`
}
