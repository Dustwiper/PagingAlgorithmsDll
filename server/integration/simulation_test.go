package integration

import (
	"fmt"
	"net/http"
	"testing"
)

func runSimulationFixture(t *testing.T, id int) {
	t.Helper()
	fixture := integrationLoadFixture(t, id)
	server := NewTestServer(t)
	client := integrationHTTPClient(t, server.Client())
	response, err := integrationRequest(client, http.MethodPost, server.URL+"/api/simulate", "application/json", fixture.Input)
	if err != nil {
		t.Fatalf("POST: %v", err)
	}
	integrationReport(t, fmt.Sprintf("INT-%02d", id), integrationSummary(response))
	integrationCheckFixture(t, response, fixture)
}

func TestINT01_Comparison(t *testing.T)   { runSimulationFixture(t, 1) }
func TestINT02_SingleFrame(t *testing.T)  { runSimulationFixture(t, 2) }
func TestINT03_MaxFrames(t *testing.T)    { runSimulationFixture(t, 3) }
func TestINT04_EmptyInitial(t *testing.T) { runSimulationFixture(t, 4) }
func TestINT05_EmptyQuery(t *testing.T)   { runSimulationFixture(t, 5) }
func TestINT06_MaxQuery(t *testing.T)     { runSimulationFixture(t, 6) }
func TestINT07_SignedPages(t *testing.T)  { runSimulationFixture(t, 7) }

func TestINT08_RepeatedSimulation(t *testing.T) {
	server := NewTestServer(t)
	client := integrationHTTPClient(t, server.Client())
	// Alternate dissimilar inputs, then repeat the first; no state may leak.
	for _, id := range []int{1, 2, 7, 1} {
		fixture := integrationLoadFixture(t, id)
		r, err := integrationRequest(client, http.MethodPost, server.URL+"/api/simulate", "application/json", fixture.Input)
		if err != nil {
			t.Fatal(err)
		}
		t.Logf("fixture %02d: %s", id, integrationSummary(r))
		integrationCheckFixture(t, r, fixture)
	}
	integrationReport(t, "INT-08", fmt.Sprintf("4 responses checked; all matched: %t", !t.Failed()))
}
