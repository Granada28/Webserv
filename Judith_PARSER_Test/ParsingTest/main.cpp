#include "process.hpp"

void serve_request(HttpParser parser);
// ------------------------------------------------------------
// Print parsed result
// ------------------------------------------------------------

void HttpParser::print_result()
{
    std::cout << "\n========== RESULT " << _n << "==========\n";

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

    std::cout << "Body: "
            << _req.body << "\n";

    std::cout << "============================\n";
}

int main()
{    
    std::cout << "\n========== Valid Requests ==========\n";

    std::string request =
        "GET /index.html?ThisIsAQuery HTTP/1.1\r\n"
        "Host: example.com\r\n"
        "User-Agent: test-client\r\n"
        "Accept: text/html\r\n"
        "Content-Length: 5\r\n"
        "\r\n\r\n"
        "Hello";

    HttpParser parser(1);
        
    parser.feed(request.data(), request.size());
    parser.process();
    if (parser.get_state() == PS_HEADERS_COMPLETE) {
        std::cout << "Test for HEADERCOMPLETE" << std::endl;
        parser.chunked_or_length();
    }
    parser.process();

    parser.print_result();


    //if(parser.is_complete()) 
        //serve_request(parser); //http request is RFC syntax and format ok. //routing -> Check if Request fits the config rules, location blocks, files exist etc. //Serve CGI or Static BODY

}


