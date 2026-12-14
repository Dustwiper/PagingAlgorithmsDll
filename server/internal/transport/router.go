package transport

import "net/http"

func NewRouter() *http.ServeMux {
	mux := http.NewServeMux()

	mux.HandleFunc("POST /api/simulate", handleSimulation)
	mux.HandleFunc("GET /api/health", handleHealth)

	return mux
}
