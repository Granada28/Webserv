
#include "header.hpp"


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
    if (_state == PS_COMPLETE)
        std::cout << "State: COMPLETE\n";
    else if (_state == PS_BODY_CONTENT_LENGTH)
        std::cout << "State: BODY_CONTENT_LENGTH\n";
    else if (_state == PS_BODY_CHUNKED)
        std::cout << "State: BODY_CHUNKED\n";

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
        "Host: example.com\r\n"
        "User-Agent: test-client\r\n"
        "Accept: text/html\r\n"
        "Content-Length: 5\r\n"
        "\r\n"
        "Hello";
        HttpParser parser(1, request);
        parser.parse_headers();
        parser.print_result();

    request =
    "Host:example.com\r\n"
    "User-Agent:test\r\n"
    "\r\n";
        HttpParser parser2(2, request);
        parser2.parse_headers();
        parser2.print_result();

    request =
    "Host:     example.com     \r\n"
    "User-Agent:\ttest\t\r\n"
    "\r\n";
        HttpParser parser3(3, request);
        parser3.parse_headers();
        parser3.print_result();  

    request =
    "Host: example.com\r\n"
    "X-Test_123: hello\r\n"
    "X!#$%&'*+-.^_`|~: value\r\n"
    "\r\n";
        HttpParser parser4(4, request);
        parser4.parse_headers();
        parser4.print_result();  

    std::cout << "\n\n\n========== InValid Requests ==========\n";

    request =
    "Host: example.com\r\n"
    "User Agent: test\r\n"
    "\r\n";
        HttpParser parser5(5, request);
        parser5.parse_headers();
        parser5.print_result();  //Space inside header name

    request =
    "Host : example.com\r\n"
    "\r\n";
        HttpParser parser6(6, request);
        parser6.parse_headers();
        parser6.print_result();  //Space before colon

    request =
    "Host\t: example.com\r\n"
    "\r\n";
        HttpParser parser7(7, request);
    parser7.parse_headers();
    parser7.print_result();  //Tab before colon

    request =
    "Host: example.com\r\n"
    ": something\r\n"
    "\r\n";
        HttpParser parser8(8, request);
        parser8.parse_headers();
        parser8.print_result();  //. Empty header name

    return 0;
}