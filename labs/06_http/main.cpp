#include <iostream>
#include <string>
#include <curl/curl.h>

// constexpr const char* URL =
//     "http://127.0.0.1:8080/status";
constexpr const char* URL =
    "http://127.0.0.1:8080/invalid";
    
size_t write_callback(char* data, size_t size,
                      size_t nmemb, void* userdata)
{
    size_t bytes = size * nmemb;

    auto* response = static_cast<std::string*>(userdata);
    response->append(data, bytes);

    return bytes;
}

int run_get()
{
    CURL* curl = curl_easy_init();

    if (!curl) return 1;

    std::string response;
    long statusCode = 0;

    curl_easy_setopt(curl, CURLOPT_URL, URL);
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 5L);

    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,
                     write_callback);

    curl_easy_setopt(curl, CURLOPT_WRITEDATA,
                     &response);

    CURLcode result = curl_easy_perform(curl);

    if (result != CURLE_OK) {
        std::cerr << curl_easy_strerror(result) << '\n';
        curl_easy_cleanup(curl);
        return 1;
    }

    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE,
                      &statusCode);

    std::cout << "HTTP Status: " << statusCode << '\n';
    std::cout << "Response: " << response << '\n';

    curl_easy_cleanup(curl);

    return (statusCode == 200) ? 0 : 1;
}

int run_post()
{
    CURL* curl = curl_easy_init();

    if (!curl) return 1;

    std::string response;
    long statusCode = 0;

    std::string payload =
        R"({"temperature":28,"humidity":65})";

    curl_slist* headers = nullptr;

    headers = curl_slist_append(
        headers, "Content-Type: application/json"
    );

    if (!headers) {
        curl_easy_cleanup(curl);
        return 1;
    }

    curl_easy_setopt(curl, CURLOPT_URL,
                     "http://127.0.0.1:8080/telemetry");

    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 5L);

    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,
                     write_callback);

    curl_easy_setopt(curl, CURLOPT_WRITEDATA,
                     &response);

    CURLcode result = curl_easy_perform(curl);

    if (result == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE,
                          &statusCode);

        std::cout << "HTTP Status: " << statusCode << '\n';
        std::cout << "Response: " << response << '\n';
    } else {
        std::cerr << curl_easy_strerror(result) << '\n';
    }

    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);

    return (result == CURLE_OK && statusCode == 200) ? 0 : 1;
}

int main(int argc, char* argv[])
{
    if (argc != 2) return 1;

    std::string mode = argv[1];

    if (mode != "get" && mode != "post")
        return 1;

    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        return 1;

    int result = (mode == "get") ? run_get() : run_post();

    curl_global_cleanup();

    return result;
}   