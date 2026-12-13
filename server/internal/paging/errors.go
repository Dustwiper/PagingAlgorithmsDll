package paging

import "errors"

var (
	ErrNullPointer = errors.New("null pointer")

	ErrZeroMemoryFrames = errors.New("zero memory frames")

	ErrMemoryLimitExceeded = errors.New("memory frames limit exceeded")

	ErrQueryLimitExceeded = errors.New("query length limit exceeded")

	ErrExceededMemory = errors.New("initial pages exceed memory capacity")

	ErrDuplicatePages = errors.New("duplicate initial pages")

	ErrAllocation = errors.New("memory allocation failed")

	ErrInternal = errors.New("internal library error")
)

var ErrPageOutOfRange = errors.New("page number is out of C.int range")
