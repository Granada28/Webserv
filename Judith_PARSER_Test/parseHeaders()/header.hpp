
#include <iostream>
#include <string>
#include <map>
#include <cctype>


#define MAX_HEADER_SIZE 8192
#define MAX_BODY_SIZE 1048576

enum ParseError {
  ERR_NONE = 0,
  ERR_BAD_REQUEST = 400,
  ERR_TOO_LARGE = 413,
  ERR_NOT_IMPLEMENTED = 501
};

enum ParseState {
  PS_REQUEST_LINE,
  PS_HEADERS,
  PS_BODY_CONTENT_LENGTH,
  PS_BODY_CHUNKED,
  PS_COMPLETE,
  PS_ERROR
};

struct HttpRequest
{
    std::string method;
    std::string path;
    std::string query; 
    std::string version;

    std::map<std::string, std::string> headers;
    std::string body;
    size_t content_length;      //(J) brauche eventuell Noch Content Type Header
    std::string content_type;

    HttpRequest() : content_length(0) {}
};

class HttpParser
{
private:
    std::string _raw;
    HttpRequest _req;
    ParseState  _state;
    ParseError  _error;

public:
    HttpParser(int number, const std::string& raw)
        : _raw(raw), _state(PS_HEADERS)
    {
        // For this test, assume the request line was already parsed.
        _req.version = "HTTP/1.1";
        n = number;
    }


    //headers
    bool parse_headers();
    bool headers_arrived();
    bool check_host();
    bool chunked_or_length();
    bool is_valid_key(const std::string& key);

    bool set_error(ParseError error);

    void print_result(); //for testing
    int n;
};

