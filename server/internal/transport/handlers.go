package transport

import (
	"encoding/json"
	"errors"
	"io"
	"log"
	"mime"
	"net/http"

	"github.com/Dustwiper/PagingAlgorithmsDll/server/internal/paging"
	"github.com/Dustwiper/PagingAlgorithmsDll/server/internal/service"
)

func writeJSON(
	w http.ResponseWriter,
	statusCode int,
	data any,
) {
	jsonData, err := json.Marshal(data)

	if err != nil {
		log.Printf("failed to marshal JSON: %v", err)
		statusCode = http.StatusInternalServerError
		jsonData = []byte(`{"code":"INTERNAL_ERROR","message":"internal server error"}`)
	}

	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(statusCode)

	if _, err := w.Write(jsonData); err != nil {
		log.Printf("failed to write JSON response: %v", err)
	}

}

func handleSimulation(w http.ResponseWriter, r *http.Request) {
	// Проверка формата сообщения.
	mediaType, _, err := mime.ParseMediaType(
		r.Header.Get("Content-Type"),
	)

	if err != nil || mediaType != "application/json" {
		writeJSON(w, http.StatusUnsupportedMediaType, ErrorResponse{
			Code:    "UNSUPPORTED_MEDIA_TYPE",
			Message: "Content-Type must be application/json",
		})
		return
	}

	// Ограничение размера входного сообщения.
	r.Body = http.MaxBytesReader(w, r.Body, 4096)

	// Чтение тела запроса.
	body, err := io.ReadAll(r.Body)

	// Проверка превышения допустимого размера.
	var sizeErr *http.MaxBytesError

	if errors.As(err, &sizeErr) {
		writeJSON(w, http.StatusRequestEntityTooLarge, ErrorResponse{
			Code:    "REQUEST_TOO_LARGE",
			Message: "request body exceeds 4096 bytes",
		})
		return
	}

	// Обработка остальных ошибок чтения.
	if err != nil {
		writeJSON(w, http.StatusBadRequest, ErrorResponse{
			Code:    "BAD_REQUEST",
			Message: "failed to read request body",
		})
		return
	}

	// Десериализация входных данных.
	var input *paging.SimulationInput

	err = json.Unmarshal(body, &input)

	if err != nil || input == nil {
		writeJSON(w, http.StatusBadRequest, ErrorResponse{
			Code:    "BAD_REQUEST",
			Message: "invalid JSON request body",
		})
		return
	}

	// Выполнение моделирования.
	result := service.Simulate(*input)

	// Формирование сетевого ответа.
	response := convertSimulationToResponse(result)

	// Отправка ответа клиенту.
	writeJSON(w, http.StatusOK, response)
}

func handleHealth(w http.ResponseWriter, r *http.Request) {
	writeJSON(w, http.StatusOK, map[string]string{
		"status": "ok",
	})
}
