#include "request.hpp"


// ------------------------------------------------------------
// Print parsed result
// ------------------------------------------------------------

void HttpParser::print_result()
{
    std::cout << "\n========== RESULT " << n << "==========\n";

    if (_state == PS_ERROR){
        std::cout << "State: ERROR\n";
        std::cout << "============================\n";
        return;
    }
    if (_state == PS_HEADERS)
        std::cout << "State: PS_HEADERS\n";
    else if (_state == PS_COMPLETE)
        std::cout << "State: COMPLETE\n";
    else if (_state == PS_BODY_CONTENT_LENGTH)
        std::cout << "State: BODY_CONTENT_LENGTH\n";
    else if (_state == PS_BODY_CHUNKED)
        std::cout << "State: BODY_CHUNKED\n";

    std::cout << "\nRequest Line:\n";
    std::cout << "Method: " << _req.method << std::endl;
    std::cout << "Version: " << _req.version << std::endl;
    std::cout << "Path: " << _req.path << std::endl;
    std::cout << "Query: " << _req.query << std::endl;


    std::cout << "\nHeaders:\n";

    for (std::map<std::string, std::string>::iterator it =
             _req.headers.begin();
         it != _req.headers.end();
         ++it)
    {
        std::cout << "[" << it->first << "] = ["
                  << it->second << "]\n";
    }

    std::cout << "Content-Length: "
              << _req.content_length << "\n";

    std::cout << "============================\n";
}

int main()
{    
    std::cout << "\n========== Valid Requests ==========\n";

    std::string request =
        "GET //../index.html HTTP/1.1\r\n";

    HttpParser parser1(1, request);
    parser1.parse_request_line();
    parser1.print_result();

    return 0;
}