package integration

// Модуль вспомогательных функций

import (
	"net/http/httptest"
	"testing"

	"github.com/Dustwiper/PagingAlgorithmsDll/server/internal/transport"
)

func NewTestServer(t *testing.T) *httptest.Server {
	// Обозначение функции как вспомогательной
	t.Helper()

	// Создание тестового сервера
	server := httptest.NewServer(transport.NewRouter())

	// Закрытие сервера после завершения теста
	t.Cleanup(server.Close)

	return server
}
