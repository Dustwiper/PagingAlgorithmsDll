package main

import (
	"flag"
	"log"
	"net/http"
	"time"

	"github.com/Dustwiper/PagingAlgorithmsDll/server/internal/transport"
)

func main() {
	addr := flag.String("addr", "127.0.0.1:8080", "server address")
	flag.Parse()

	router := transport.NewRouter()

	server := &http.Server{
		Addr:              *addr,
		Handler:           router,
		ReadTimeout:       10 * time.Second,
		ReadHeaderTimeout: 5 * time.Second,
		WriteTimeout:      15 * time.Second,
		IdleTimeout:       60 * time.Second,
	}

	log.Printf("Server started on %s", server.Addr)

	if err := server.ListenAndServe(); err != nil {
		log.Fatal(err)
	}
}
