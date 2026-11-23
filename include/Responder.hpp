#ifndef RESPONDER_HPP
#define RESPONDER_HPP

#include "HttpParser.hpp"
#include "tempMono.hpp"

struct Response
{
    std::string                        statusCode;
    std::string                        statusMessage;
    std::map<std::string, std::string> headers;
    std::vector<std::string>           set_cookies;
    std::string                        body;
    std::string                        raw_response;

    void serialize();
    void reset();
    void addCookie(const std::string& name, const std::string& value,
                   const std::string& path = "/", int max_age = -1,
                   bool http_only = false);

    static std::string getHttpStatusMessage(int statusCode);
};

#endif
