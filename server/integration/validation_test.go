package integration

import (
	"encoding/json"
	"fmt"
	"net/http"
	"strings"
	"testing"
)

func runValidationCase(t *testing.T, id string, body string, code string) {
	t.Helper()
	server := NewTestServer(t)
	client := integrationHTTPClient(t, server.Client())
	r, err := integrationRequest(client, http.MethodPost, server.URL+"/api/simulate", "application/json", []byte(body))
	if err != nil {
		t.Fatal(err)
	}
	integrationReport(t, id, integrationSummary(r))
	integrationCheckHTTP(t, r, http.StatusOK, "application/json")
	var algorithms map[string]struct {
		Output json.RawMessage `json:"output"`
		Error  *struct {
			Code    string `json:"code"`
			Message string `json:"message"`
		} `json:"error"`
	}
	if err := json.Unmarshal(r.body, &algorithms); err != nil {
		t.Fatal(err)
	}
	for _, name := range []string{"fifo", "lru"} {
		result, ok := algorithms[name]
		if !ok {
			t.Errorf("missing algorithm %s", name)
			continue
		}
		if string(result.Output) != "null" {
			t.Errorf("%s: expected explicit null output, got %s", name, result.Output)
		}
		if result.Error == nil {
			t.Errorf("%s: missing error", name)
			continue
		}
		if result.Error.Code != code {
			t.Errorf("%s: got %q, want %q", name, result.Error.Code, code)
		}
		if strings.TrimSpace(result.Error.Message) == "" {
			t.Errorf("%s: empty error message", name)
		}
	}
}
func TestINT09_ZeroFrames(t *testing.T) {
	runValidationCase(t, "INT-09", `{"initialPages":[],"queryLine":[1],"memoryFrames":0}`, "ZERO_MEMORY_FRAMES")
}
func TestINT10_TooManyFrames(t *testing.T) {
	runValidationCase(t, "INT-10", `{"initialPages":[],"queryLine":[1],"memoryFrames":11}`, "MEMORY_LIMIT_EXCEEDED")
}
func TestINT11_InitialOverflow(t *testing.T) {
	runValidationCase(t, "INT-11", `{"initialPages":[1,2],"queryLine":[3],"memoryFrames":1}`, "EXCEEDED_MEMORY")
}
func TestINT12_DuplicatePages(t *testing.T) {
	runValidationCase(t, "INT-12", `{"initialPages":[1,1],"queryLine":[3],"memoryFrames":3}`, "DUPLICATE_PAGES")
}
func TestINT13_TooManyRequests(t *testing.T) {
	runValidationCase(t, "INT-13", fmt.Sprintf(`{"initialPages":[],"queryLine":[%s1],"memoryFrames":3}`, strings.Repeat("1,", 30)), "QUERY_LIMIT_EXCEEDED")
}
func TestINT14_PageOutOfRange(t *testing.T) {
	// The target environment is amd64 Linux: Go int is 64-bit, C int is 32-bit.
	runValidationCase(t, "INT-14", `{"initialPages":[],"queryLine":[2147483648],"memoryFrames":3}`, "PAGE_OUT_OF_RANGE")
}
