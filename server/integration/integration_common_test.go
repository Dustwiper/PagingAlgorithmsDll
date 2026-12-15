package integration

import (
	"bytes"
	"encoding/json"
	"fmt"
	"io"
	"mime"
	"net/http"
	"os"
	"reflect"
	"testing"
	"time"
)

// A wire-level fixture deliberately does not import server DTO types:
// a change to the server's JSON contract must be detected by the tests.
type integrationFixture struct {
	Input    json.RawMessage `json:"input"`
	Expected json.RawMessage `json:"expected"`
}

type wireResponse struct {
	status int
	header http.Header
	body   []byte
}

func integrationHTTPClient(t *testing.T, client *http.Client) *http.Client {
	t.Helper()
	client.Timeout = 5 * time.Second
	return client
}

func integrationRequest(client *http.Client, method, url, contentType string, body []byte) (wireResponse, error) {
	req, err := http.NewRequest(method, url, bytes.NewReader(body))
	if err != nil {
		return wireResponse{}, err
	}
	if contentType != "" {
		req.Header.Set("Content-Type", contentType)
	}
	response, err := client.Do(req)
	if err != nil {
		return wireResponse{}, err
	}
	defer response.Body.Close()
	data, err := io.ReadAll(response.Body)
	return wireResponse{response.StatusCode, response.Header.Clone(), data}, err
}

func integrationJSON(body []byte) (any, error) {
	var result any
	// Unmarshal also rejects extra trailing JSON values.
	err := json.Unmarshal(body, &result)
	return result, err
}

func integrationMediaType(r wireResponse) string {
	media, _, err := mime.ParseMediaType(r.header.Get("Content-Type"))
	if err != nil {
		return ""
	}
	return media
}

func integrationCheckHTTP(t *testing.T, r wireResponse, status int, media string) {
	t.Helper()
	if r.status != status {
		t.Errorf("HTTP status: got %d, want %d", r.status, status)
	}
	if got := integrationMediaType(r); got != media {
		t.Errorf("Content-Type: got %q, want %q", got, media)
	}
}

// A structured log record is consumed by the report generator.
func integrationReport(t *testing.T, id, actual string) {
	t.Helper()
	payload, _ := json.Marshal(map[string]string{"id": id, "actual": actual})
	t.Logf("REPORT %s", payload)
}

func integrationLoadFixture(t *testing.T, id int) integrationFixture {
	t.Helper()
	data, err := os.ReadFile(fmt.Sprintf("testdata/int%02d.json", id))
	if err != nil {
		t.Fatal(err)
	}
	var fixture integrationFixture
	if err := json.Unmarshal(data, &fixture); err != nil {
		t.Fatal(err)
	}
	return fixture
}

func integrationCheckFixture(t *testing.T, r wireResponse, fixture integrationFixture) {
	t.Helper()
	integrationCheckHTTP(t, r, http.StatusOK, "application/json")
	actual, err := integrationJSON(r.body)
	if err != nil {
		t.Fatalf("invalid JSON: %v; body=%s", err, r.body)
	}
	expected, err := integrationJSON(fixture.Expected)
	if err != nil {
		t.Fatalf("invalid fixture: %v", err)
	}
	if !reflect.DeepEqual(actual, expected) {
		t.Errorf("response mismatch\nactual: %s\nexpected: %s", r.body, fixture.Expected)
	}
}

// Summarize actual response, including sentinel row and fault counts.
func integrationSummary(r wireResponse) string {
	type row struct {
		State []int `json:"currentMemoryState"`
		Fault bool  `json:"isPageFault"`
	}
	type algorithm struct {
		Output *struct {
			History []row `json:"iterationsHistory"`
		} `json:"output"`
		Error *struct {
			Code string `json:"code"`
		} `json:"error"`
	}
	var response struct {
		FIFO algorithm `json:"fifo"`
		LRU  algorithm `json:"lru"`
	}
	if err := json.Unmarshal(r.body, &response); err != nil {
		return fmt.Sprintf("HTTP %d; invalid JSON: %v", r.status, err)
	}
	summarize := func(a algorithm) string {
		if a.Error != nil {
			return a.Error.Code
		}
		if a.Output == nil || len(a.Output.History) == 0 {
			return "missing history"
		}
		h := a.Output.History
		faults := 0
		for _, row := range h[:len(h)-1] {
			if row.Fault {
				faults++
			}
		}
		return fmt.Sprintf("rows=%d, faults=%d, final=%v", len(h), faults, h[len(h)-1].State)
	}
	return fmt.Sprintf("HTTP %d; FIFO: %s; LRU: %s", r.status, summarize(response.FIFO), summarize(response.LRU))
}
