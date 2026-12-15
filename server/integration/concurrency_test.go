package integration

import (
	"fmt"
	"net/http"
	"reflect"
	"testing"
)

func TestINT24_ConcurrentRequests(t *testing.T) {
	server := NewTestServer(t)
	client := integrationHTTPClient(t, server.Client())
	fixtures := []integrationFixture{integrationLoadFixture(t, 1), integrationLoadFixture(t, 7)}
	const count = 24
	type result struct {
		index    int
		response wireResponse
		err      error
	}
	results := make(chan result, count)
	start := make(chan struct{})
	for i := 0; i < count; i++ {
		go func(index int) {
			<-start
			r, err := integrationRequest(client, http.MethodPost, server.URL+"/api/simulate", "application/json", fixtures[index%len(fixtures)].Input)
			results <- result{index, r, err}
		}(i)
	}
	close(start)
	matched := 0
	for i := 0; i < count; i++ {
		item := <-results
		if item.err != nil {
			t.Errorf("request %d: %v", item.index, item.err)
			continue
		}
		actual, err := integrationJSON(item.response.body)
		expected, expectedErr := integrationJSON(fixtures[item.index%len(fixtures)].Expected)
		if err != nil || expectedErr != nil || item.response.status != 200 || integrationMediaType(item.response) != "application/json" || !reflect.DeepEqual(actual, expected) {
			t.Errorf("request %d: HTTP %d; got %s; decode errors %v, %v", item.index, item.response.status, item.response.body, err, expectedErr)
			continue
		}
		matched++
	}
	integrationReport(t, "INT-24", fmt.Sprintf("%d/%d full responses matched", matched, count))
}
