#pragma once
#include <string>

class NetworkClient {
public:
    // Performs an HTTP POST request, returning the raw response body.
    static std::string post(const std::string& url, const std::string& headers, const std::string& body);
};
