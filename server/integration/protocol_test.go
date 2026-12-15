package integration

import (
	"encoding/json"
	"fmt"
	"net/http"
	"slices"
	"strings"
	"testing"
)

// INT-15: corrected version of the original TestHealth.
func TestHealth(t *testing.T) {
	server := NewTestServer(t)
	client := integrationHTTPClient(t, server.Client())
	r, err := integrationRequest(client, http.MethodGet, server.URL+"/api/health", "", nil)
	if err != nil {
		t.Fatalf("GET: %v", err)
	}
	var data map[string]string
	if err := json.Unmarshal(r.body, &data); err != nil {
		t.Fatalf("decode health: %v", err)
	}
	integrationReport(t, "INT-15", fmt.Sprintf("HTTP %d; Content-Type=%s; status=%q", r.status, r.header.Get("Content-Type"), data["status"]))
	integrationCheckHTTP(t, r, http.StatusOK, "application/json")
	if value, exists := data["status"]; !exists || value != "ok" {
		t.Errorf("status: got %q (exists=%t), want ok", value, exists)
	}
}

func runProtocolCase(t *testing.T, id, method, path, contentType, body string, status int, code string) {
	t.Helper()
	server := NewTestServer(t)
	client := integrationHTTPClient(t, server.Client())
	r, err := integrationRequest(client, method, server.URL+path, contentType, []byte(body))
	if err != nil {
		t.Fatal(err)
	}
	if code != "" {
		var response struct {
			Code    string `json:"code"`
			Message string `json:"message"`
		}
		if err := json.Unmarshal(r.body, &response); err != nil {
			t.Fatalf("decode error response: %v; body=%s", err, r.body)
		}
		integrationReport(t, id, fmt.Sprintf("HTTP %d; code=%s; Content-Type=%s", r.status, response.Code, integrationMediaType(r)))
		integrationCheckHTTP(t, r, status, "application/json")
		if response.Code != code {
			t.Errorf("code: got %q, want %q", response.Code, code)
		}
		if strings.TrimSpace(response.Message) == "" {
			t.Error("missing error message")
		}
	} else {
		integrationReport(t, id, fmt.Sprintf("HTTP %d; Content-Type=%s; Allow=%s", r.status, integrationMediaType(r), r.header.Get("Allow")))
		integrationCheckHTTP(t, r, status, "text/plain")
		if status == http.StatusMethodNotAllowed && !slices.Contains(strings.Split(r.header.Get("Allow"), ", "), "POST") {
			t.Errorf("Allow does not include POST: %q", r.header.Get("Allow"))
		}
	}
}
func TestINT16_MalformedJSON(t *testing.T) {
	runProtocolCase(t, "INT-16", "POST", "/api/simulate", "application/json", `{"memoryFrames":`, 400, "BAD_REQUEST")
}
func TestINT17_EmptyBody(t *testing.T) {
	runProtocolCase(t, "INT-17", "POST", "/api/simulate", "application/json", "", 400, "BAD_REQUEST")
}
func TestINT18_NullBody(t *testing.T) {
	runProtocolCase(t, "INT-18", "POST", "/api/simulate", "application/json", "null", 400, "BAD_REQUEST")
}
func TestINT19_WrongType(t *testing.T) {
	runProtocolCase(t, "INT-19", "POST", "/api/simulate", "application/json", `{"memoryFrames":"three"}`, 400, "BAD_REQUEST")
}
func TestINT20_UnknownPath(t *testing.T) {
	runProtocolCase(t, "INT-20", "GET", "/api/unknown", "", "", 404, "")
}
func TestINT21_WrongMethod(t *testing.T) {
	runProtocolCase(t, "INT-21", "GET", "/api/simulate", "", "", 405, "")
}
func TestINT22_TooLarge(t *testing.T) {
	// Syntactically valid JSON, with 4097 bytes, so the size check is isolated.
	base := `{"memoryFrames":1,"queryLine":[],"initialPages":[]}`
	body := base + strings.Repeat(" ", 4097-len(base))
	runProtocolCase(t, "INT-22", "POST", "/api/simulate", "application/json", body, 413, "REQUEST_TOO_LARGE")
}
func TestINT23_WrongMediaType(t *testing.T) {
	runProtocolCase(t, "INT-23", "POST", "/api/simulate", "text/plain", `{"memoryFrames":1}`, 415, "UNSUPPORTED_MEDIA_TYPE")
}
