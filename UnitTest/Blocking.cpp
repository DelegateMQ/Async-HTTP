// Unit tests for Async-HTTP (Group 2: Blocking API — GetWait / PostWait)

#include "async_http.h"
#include "delegate-mq/DelegateMQ.h"
#include <iostream>
#include <string>

using namespace async;

// -----------------------------------------------------------------------------
// Test 1: GetWait returns 200 for a known-good URL
// -----------------------------------------------------------------------------
static void Test_GetWait_Success(AsyncHttp& http)
{
    HttpResponse resp = http.GetWait("https://httpbin.org/get", std::chrono::seconds(10));

    DMQ_ASSERT_TRUE(resp.ok());
    DMQ_ASSERT_TRUE(resp.statusCode == 200);
    DMQ_ASSERT_TRUE(!resp.body.empty());
    DMQ_ASSERT_TRUE(resp.error.empty());

    std::cout << "  GetWait 200 OK (body length=" << resp.body.size() << ")" << std::endl;
}

// -----------------------------------------------------------------------------
// Test 2: GetWait reflects non-2xx status codes correctly
// -----------------------------------------------------------------------------
static void Test_GetWait_404(AsyncHttp& http)
{
    HttpResponse resp = http.GetWait("https://httpbin.org/status/404", std::chrono::seconds(10));

    DMQ_ASSERT_TRUE(!resp.ok());
    DMQ_ASSERT_TRUE(resp.statusCode == 404);
    DMQ_ASSERT_TRUE(resp.error.empty());  // HTTP error, not a transport error

    std::cout << "  GetWait 404 status confirmed" << std::endl;
}

// -----------------------------------------------------------------------------
// Test 3: GetWait with bad host returns a transport error
// -----------------------------------------------------------------------------
static void Test_GetWait_ConnectionError(AsyncHttp& http)
{
    HttpResponse resp = http.GetWait("http://this.host.does.not.exist.invalid/",
                                     std::chrono::seconds(10));

    DMQ_ASSERT_TRUE(!resp.ok());
    DMQ_ASSERT_TRUE(!resp.error.empty());

    std::cout << "  GetWait connection error: " << resp.error << std::endl;
}

// -----------------------------------------------------------------------------
// Test 4: PostWait sends body and receives echo from httpbin
// -----------------------------------------------------------------------------
static void Test_PostWait_Success(AsyncHttp& http)
{
    std::string body        = "{\"key\":\"value\"}";
    std::string contentType = "application/json";

    HttpResponse resp = http.PostWait("https://httpbin.org/post", body, contentType,
                                      std::chrono::seconds(10));

    DMQ_ASSERT_TRUE(resp.ok());
    DMQ_ASSERT_TRUE(resp.statusCode == 200);
    // httpbin echoes the posted body in the "data" field of the JSON response
    DMQ_ASSERT_TRUE(resp.body.find("key") != std::string::npos);

    std::cout << "  PostWait 200 OK (body length=" << resp.body.size() << ")" << std::endl;
}

// -----------------------------------------------------------------------------
// Test 5: PostWait reflects 400 status
// -----------------------------------------------------------------------------
static void Test_PostWait_StatusError(AsyncHttp& http)
{
    HttpResponse resp = http.PostWait("https://httpbin.org/status/400", "", "text/plain",
                                      std::chrono::seconds(10));

    DMQ_ASSERT_TRUE(!resp.ok());
    DMQ_ASSERT_TRUE(resp.statusCode == 400);

    std::cout << "  PostWait 400 status confirmed" << std::endl;
}

// -----------------------------------------------------------------------------
// Test 6: Sequential requests reuse the curl handle correctly
// -----------------------------------------------------------------------------
static void Test_SequentialRequests(AsyncHttp& http)
{
    for (int i = 0; i < 3; ++i) {
        HttpResponse resp = http.GetWait("https://httpbin.org/get", std::chrono::seconds(10));
        DMQ_ASSERT_TRUE(resp.ok());
    }
    std::cout << "  3 sequential requests succeeded" << std::endl;
}

// -----------------------------------------------------------------------------
// Test 7: HTTP 429 is retried, then returned once the retries run out
// -----------------------------------------------------------------------------
static void Test_RateLimitRetry(AsyncHttp& http)
{
    // httpbin.org/status/429 always answers 429: 2 retries, 200 ms apart (or the
    // server's Retry-After, if it sends one), so at least 400 ms before the result.
    http.SetRateLimitRetry(2, std::chrono::milliseconds(200));
    auto start = std::chrono::steady_clock::now();
    HttpResponse resp = http.GetWait("https://httpbin.org/status/429", std::chrono::seconds(30));
    auto elapsed = std::chrono::steady_clock::now() - start;

    // Back to the default (3 retries, 1 s apart) for the remaining tests
    http.SetRateLimitRetry(3);

    DMQ_ASSERT_TRUE(resp.statusCode == 429);
    DMQ_ASSERT_TRUE(resp.error.empty());
    DMQ_ASSERT_TRUE(elapsed >= std::chrono::milliseconds(400));

    // Retries off: the 429 comes back at once
    http.SetRateLimitRetry(0);
    resp = http.GetWait("https://httpbin.org/status/429", std::chrono::seconds(30));
    http.SetRateLimitRetry(3);
    DMQ_ASSERT_TRUE(resp.statusCode == 429);

    std::cout << "  GetWait 429 retried, then returned ("
              << std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count()
              << " ms)" << std::endl;
}

// -----------------------------------------------------------------------------
// Main entry point
// -----------------------------------------------------------------------------
void Blocking_UT(AsyncHttp& http)
{
    std::cout << "Running HTTP Blocking API Tests..." << std::endl;

    Test_GetWait_Success(http);
    Test_GetWait_404(http);
    Test_GetWait_ConnectionError(http);
    Test_PostWait_Success(http);
    Test_PostWait_StatusError(http);
    Test_SequentialRequests(http);
    Test_RateLimitRetry(http);

    std::cout << "HTTP Blocking API Tests Passed!" << std::endl;
}
