package integration

import (
	"encoding/json"
	"testing"
)

func TestHealth(t *testing.T) {
	// Создание сервера из вспомогательной функции
	server := NewTestServer(t)

	// Создание клиента, сконфигурированного для отдачи запросов серверу
	client := server.Client()

	// URL запроса
	url := server.URL + "/api/health"

	// Отправка запроса и получение ответа
	response, err := client.Get(url)

	if err != nil {
		t.Errorf("error sending GET request: %ev", err)
	}

	var data map[string]string

	// Создание декодера
	dec := json.NewDecoder(response.Body)

	// Проверка ошибки декодировки
	if err := dec.Decode(&data); err != nil {
		t.Errorf("error decoding json format: %v", err)
	}

	value, exists := data["status"]

	if !exists {
		t.Errorf("value 'status' doesn't exist!")
	} else {
		t.Logf("Status value: %v", value)
	}

	t.Logf("Status-code: %v", response.StatusCode)
	t.Logf("Content-Type: %v", response.Header.Get("Content-Type"))
	t.Logf("Status: %v", response.Status)

}
