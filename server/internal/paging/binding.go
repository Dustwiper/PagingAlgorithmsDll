package paging

/*
#cgo CFLAGS: -I${SRCDIR}/../../../dll_api/api_headers
#cgo LDFLAGS: -L${SRCDIR}/../../../build -lPaging_Algorithm_lib

#include "paging_api.h"
*/
import "C"
import "fmt"

func CheckBinding() {
	var input C.SimulationInput
	var output *C.SimulationOutput

	input.m_memoryFrames = 3

	status := C.runFIFO(&input, &output)

	fmt.Println("Status:", status)

	if status != C.PAGING_SUCCESS || output == nil {
		return
	}

	defer C.freeSimulationOutput(output)

	fmt.Println("HistoryLength: ", output.m_iterationsHistoryLength)
}
